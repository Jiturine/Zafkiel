#include "Function/Render/Passes/TemporalAAPass.h"
#include "Function/RHI/RHI.h"

namespace Zafkiel
{
namespace
{
float Halton(uint32 index, uint32 base)
{
    float result = 0, fraction = 1;
    while (index) { fraction /= float(base); result += fraction * float(index % base); index /= base; }
    return result;
}
RHITextureDesc HistoryDesc(uint32 width, uint32 height)
{
    return {
        .width = width,
        .height = height,
        .format = ImageFormat::RGBA16F,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Storage | ImageUsageFlags::CopySource,
        .initialState = RHITextureState::ShaderReadCompute(),
        .wrap = TextureWrap::Clamp,
        .filter = TextureFilter::Linear
    };
}
}
TemporalAAPass::TemporalAAPass()
{
    shader = GlobalRHI->CreateComputeShader("assets/shaders/TAACS.glsl");
    pipeline = GlobalRHI->CreateComputePipeline({.shader = shader.get()});
    auto *block = static_cast<ShaderReflection::UniformBlock *>(shader->GetResourceTable().GetResourceType("TAAUBO"));
    parameters = CreateRef<UniformBufferContent>(block);
    parameterPool = CreateScope<SubmissionBufferPool>(RHIBufferDesc{.size = block->GetSize(),
        .usages = BufferUsageFlags::UniformBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Dynamic});
}
void TemporalAAPass::BeginFrame(RenderFrameData &frame, const Camera &camera)
{
    const uint32 newWidth = camera.GetViewportWidth(), newHeight = camera.GetViewportHeight();
    if (!newWidth || !newHeight) Log::Fatal("TAA requires non-zero dimensions");
    const glm::vec3 forward = glm::vec3(glm::inverse(frame.viewMatrix)[2]);
    const glm::vec3 oldForward = glm::vec3(glm::inverse(previous.view)[2]);
    bool projectionChanged = false;
    for (uint32 column = 0; column < 4; ++column)
        for (uint32 row = 0; row < 4; ++row)
            projectionChanged |= std::abs(previous.projection[column][row] - frame.projectionMatrix[column][row]) > 0.0001f;
    motionValid = initialized && width == newWidth && height == newHeight &&
                  previous.cameraCutRevision == camera.GetCutRevision() && !projectionChanged &&
                  glm::length(frame.cameraPos - previous.cameraPos) < 5.0f && glm::dot(forward, oldForward) > 0.5f;
    historyValid = motionValid && history &&
            previous.light.direction == frame.directionalLight.direction &&
            previous.light.color == frame.directionalLight.color &&
            previous.light.intensity == frame.directionalLight.intensity;
    stationaryCamera = historyValid && frame.viewMatrix == previous.view && frame.projectionMatrix == previous.projection;
    width = newWidth; height = newHeight;
    if (!historyValid) sample = 0;
    current.view = frame.viewMatrix;
    current.projection = frame.projectionMatrix;
    current.cameraPos = frame.cameraPos;
    current.cameraCutRevision = camera.GetCutRevision();
    current.light = frame.directionalLight;
    current.jitter = vec2(Halton(sample % 8 + 1, 2) - 0.5f, Halton(sample % 8 + 1, 3) - 0.5f);
    current.objects.clear();
    for (const auto &object : frame.renderables)
        current.objects.emplace(uint64(object.uuid) ? uint64(object.uuid) : uint64(object.entityID),
                                PreviousObject{object.modelMatrix, object.meshAssetHandle});
    // 裁剪空间 XY 加上 jitterNDC * W；该处理不依赖 GL/Vulkan 的深度范围约定。
    for (uint32 column = 0; column < 4; ++column)
    {
        frame.projectionMatrix[column][0] += current.jitter.x * 2.0f / width * current.projection[column][3];
        frame.projectionMatrix[column][1] += current.jitter.y * 2.0f / height * current.projection[column][3];
    }
    current.viewProjection = frame.projectionMatrix * frame.viewMatrix;
    const auto completed = GlobalRHI->GetCompletedSubmission();
    std::erase_if(histories, [&](const HistoryEntry &entry)
    {
        return entry.texture != history && entry.lastSubmission <= completed &&
               (entry.texture->GetWidth() != width || entry.texture->GetHeight() != height);
    });
}
bool TemporalAAPass::HasPreviousModel(const Renderable &object) const
{
    auto it = previous.objects.find(uint64(object.uuid) ? uint64(object.uuid) : uint64(object.entityID));
    return motionValid && it != previous.objects.end() && it->second.mesh == object.meshAssetHandle;
}
mat4 TemporalAAPass::PreviousModel(const Renderable &object) const
{
    return HasPreviousModel(object) ? previous.objects.at(uint64(object.uuid) ? uint64(object.uuid) : uint64(object.entityID)).matrix : object.modelMatrix;
}
RenderGraphTextureHandle TemporalAAPass::AddPass(RenderGraph &graph, RenderGraphTextureHandle color,
    RenderGraphTextureHandle position, RenderGraphTextureHandle motion, RHIBuffer *globalUniform)
{
    output = nullptr;
    const auto completed = GlobalRHI->GetCompletedSubmission();
    for (auto &entry : histories)
        if (entry.texture != history && entry.lastSubmission <= completed &&
            entry.texture->GetWidth() == width && entry.texture->GetHeight() == height)
        { output = entry.texture; entry.pending = true; break; }
    if (!output)
    {
        output = GlobalRHICmdList->CreateTexture(HistoryDesc(width, height));
        histories.push_back({.texture = output, .pending = true});
    }
    RenderGraphTextureHandle previousTexture = color;
    if (historyValid)
    {
        previousTexture = graph.ImportTexture("TAA.History", history, RHITextureState::ShaderReadCompute(), RHITextureState::ShaderReadCompute());
        for (auto &entry : histories) if (entry.texture == history) entry.pending = true;
    }
    const auto target = graph.ImportTexture("TAA.Resolved", output,
        RHITextureState::ShaderReadCompute(), RHITextureState::ShaderReadCompute());
    parameters->SetParameter("historyValid", uint32(historyValid), ShaderFundamentalType::UInt);
    parameters->SetParameter("stationaryCamera", uint32(stationaryCamera), ShaderFundamentalType::UInt);
    parameters->SetParameter("jitterDelta", vec4(motionValid ? current.jitter - previous.jitter : vec2(0), current.jitter), ShaderFundamentalType::Float4);
    auto uniform = parameterPool->Acquire();
    GlobalRHICmdList->UpdateUniformBuffer(uniform.get(), parameters->GetData());
    graph.AddPass("TemporalAA",
        [=](RenderGraph &rg)
        {
            rg.Read(color, RenderGraphTextureUsage::ShaderResourceCompute);
            rg.Read(position, RenderGraphTextureUsage::ShaderResourceCompute);
            rg.Read(motion, RenderGraphTextureUsage::ShaderResourceCompute);
            rg.Read(previousTexture, RenderGraphTextureUsage::ShaderResourceCompute);
            rg.Write(target, RenderGraphTextureUsage::UnorderedAccess);
        },
        [=, this](RenderGraph &rg)
        {
            GlobalRHICmdList->BindComputePipeline(pipeline.get());
            pipeline->SetUniformBuffer("uGlobal", globalUniform);
            pipeline->SetUniformBuffer("uTAA", uniform.get());
            pipeline->SetTexture("uCurrent", rg.GetTexture(color));
            pipeline->SetTexture("uPosition", rg.GetTexture(position));
            pipeline->SetTexture("uMotion", rg.GetTexture(motion));
            pipeline->SetTexture("uHistory", rg.GetTexture(previousTexture));
            pipeline->SetStorageTexture("uOutput", rg.GetTexture(target));
            GlobalRHICmdList->Dispatch((width + 7) / 8, (height + 7) / 8, 1);
        });
    return target;
}
void TemporalAAPass::OnSubmitted(RHISubmissionId submission)
{
    for (auto &entry : histories) if (entry.pending) { entry.lastSubmission = submission; entry.pending = false; }
    parameterPool->OnSubmitted(submission);
    history = output;
    std::swap(previous, current);
    current.objects.clear();
    initialized = true;
    ++sample;
}

}
