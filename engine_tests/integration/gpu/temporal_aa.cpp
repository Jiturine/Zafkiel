#include "Function/Render/Passes/TemporalAAPass.h"
#include "Function/Render/Renderer.h"
#include "Function/RenderGraph/RenderGraphUtils.h"
#include <glm/gtc/packing.hpp>

namespace Zafkiel::Tests {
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
    return {.width = width, .height = height, .format = ImageFormat::RGBA16F,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Storage | ImageUsageFlags::CopySource,
        .initialState = RHITextureState::ShaderReadCompute(),
        .wrap = TextureWrap::Clamp, .filter = TextureFilter::Linear};
}

// 验证 TAA 自己判断历史是否有效，不依赖 Scene 或 Pipeline 中转版本号。
void ValidateTemporalAAHistoryGPU()
{
    TemporalAAPass taa;
    Camera camera;
    camera.SetPerspective(55, 0.1f, 100);
    camera.SetLookAtDir(vec3(0, 0, -1));
    camera.SetViewportSize(9, 5);
    DirectionalLight light;
    auto globalShader = GlobalRHI->CreateComputeShader("assets/shaders/TAACS.glsl");
    auto *block = static_cast<ShaderReflection::UniformBlock *>(globalShader->GetResourceTable().GetResourceType("GlobalUBO"));
    UniformBufferContent global(block);
    const Renderable object{0, EntityID(7), mat4(1), AssetHandle(1), AssetHandle(2), UUID(7)};
    for (uint32 step = 0; step < 21; ++step)
    {
        switch (step)
        {
        case 2: light.intensity += 1; break;
        case 5: light.direction = vec3(0, -1, 0); break;
        case 9: camera.MarkCut(); break;
        case 12: camera.SetViewportSize(11, 5); break;
        case 15: camera.SetPerspective(65, 0.1f, 100); break;
        case 18: light.color = vec3(0.5f, 1, 1); break;
        }
        const bool seed = step == 0 || step == 3 || step == 6 || step == 10 || step == 13 ||
                          step == 16 || step == 19;
        const bool resetColor = step == 2 || step == 5 || step == 9 || step == 12 || step == 15 || step == 18;
        const bool resetMotion = step == 0 || step == 9 || step == 12 || step == 15;
        RenderFrameData frame{.viewMatrix = camera.GetViewMatrix(),
                              .projectionMatrix = camera.GetProjectionMatrix(),
                              .cameraPos = camera.GetPosition(),
                              .directionalLight = light,
                              .renderables = {object}};
        taa.BeginFrame(frame, camera);
        if (taa.HasPreviousModel(object) == resetMotion || taa.PreviousModel(object) != object.modelMatrix)
            Log::Fatal("TAA confused color history with transform validity at step {}", step);
        auto replaced = object;
        replaced.meshAssetHandle = AssetHandle(3);
        if (taa.HasPreviousModel(replaced)) Log::Fatal("TAA reused transforms for a replaced mesh");
        replaced = object;
        replaced.uuid = UUID(8);
        if (taa.HasPreviousModel(replaced)) Log::Fatal("TAA reused transforms for a new object");
        const uint32 w = camera.GetViewportWidth(), h = camera.GetViewportHeight();
        const vec4 point(0, 0, -2, 1);
        const vec4 clip = frame.projectionMatrix * frame.viewMatrix * point;
        const vec4 oldClip = taa.PreviousViewProjection() * point;
        const vec2 velocity = (vec2(clip) / clip.w - vec2(oldClip) / oldClip.w) * 0.5f;
        std::vector<vec4> colors(w*h, vec4(0.8f, 0.8f, 0.8f, 1)), positions(w*h, point);
        std::vector<vec4> motions(w*h, vec4(velocity, 2, resetMotion ? 0 : 1));
        if (!seed)
            for (uint32 y = 0; y < h; ++y) colors[y*w+w/2] = vec4(0.2f, 0.2f, 0.2f, 1);
        const auto upload = [&](const std::vector<vec4> &pixels) {
            auto desc = HistoryDesc(w, h);
            desc.format = ImageFormat::RGBA32F;
            desc.usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload;
            return GlobalRHICmdList->CreateTexture(desc, Buffer(reinterpret_cast<const uint8 *>(pixels.data()), uint32(pixels.size()*sizeof(vec4))));
        };
        auto color = upload(colors), position = upload(positions), motion = upload(motions);
        global.SetParameter("viewPos", frame.cameraPos, ShaderFundamentalType::Float3);
        global.SetParameter("viewMatrix", frame.viewMatrix, ShaderFundamentalType::Mat4);
        global.SetParameter("projectionMatrix", frame.projectionMatrix, ShaderFundamentalType::Mat4);
        global.SetParameter("viewProjectionMatrix", frame.projectionMatrix * frame.viewMatrix, ShaderFundamentalType::Mat4);
        global.SetParameter("previousViewProjectionMatrix", taa.PreviousViewProjection(), ShaderFundamentalType::Mat4);
        global.SetParameter("previousViewMatrix", taa.PreviousView(), ShaderFundamentalType::Mat4);
        auto uniform = GlobalRHICmdList->CreateBuffer({.size = block->GetSize(),
            .usages = BufferUsageFlags::UniformBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Static}, global.GetData().Data<void>());
        RenderGraph graph;
        const auto import = [&](const char *name, const Ref<RHITexture> &texture) {
            return graph.ImportTexture(name, texture, RHITextureState::ShaderReadCompute(), RHITextureState::ShaderReadCompute());
        };
        const auto resolved = taa.AddPass(graph, import("Current", color), import("Position", position), import("Motion", motion), uniform.get());
        RenderGraphTextureReadback readback("TAA.HistoryPolicy");
        readback.EnqueueCopy(graph, resolved, {.textureX = w/2, .textureY = h/2, .width = 1, .height = 1}, 8);
        graph.Execute(*GlobalRHICmdList);
        // 提交时不再需要调用方保留 RenderFrameData，TAA 已在准备阶段保存自己的最小快照。
        frame = {};
        const auto submission = GlobalRHICmdList->Submit().submission;
        taa.OnSubmitted(submission);
        readback.OnSubmitted(submission);
        GlobalRHI->WaitForSubmission(submission);
        const auto pixels = readback.PollCompleted();
        if (pixels.size() != 1) Log::Fatal("TAA history policy readback incomplete");
        const float result = glm::unpackHalf2x16(uint32(pixels.front().data.Data<uint16>()[0])).x;
        if ((seed && std::abs(result - 0.8f) > 0.002f) ||
            (resetColor && std::abs(result - 0.2f) > 0.002f) ||
            (!seed && !resetColor && result < 0.45f))
            Log::Fatal("TAA history policy mismatch at step {}: {}", step, result);
    }
    Log::Info("TAA private snapshots/light/history reset/motion validity GPU validation passed");
}
}
void ValidateTemporalAAGPU()
{
    auto shader = GlobalRHI->CreateComputeShader("assets/shaders/TAACS.glsl");
    auto pipeline = GlobalRHI->CreateComputePipeline({.shader=shader.get()});
    auto *block = static_cast<ShaderReflection::UniformBlock *>(shader->GetResourceTable().GetResourceType("TAAUBO"));
    auto parameters = CreateRef<UniformBufferContent>(block);
    auto parameterPool = CreateScope<SubmissionBufferPool>(RHIBufferDesc{.size=block->GetSize(),
        .usages=BufferUsageFlags::UniformBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Dynamic});
    constexpr uint32 w = 9, h = 5;
    auto *globalBlock = static_cast<ShaderReflection::UniformBlock *>(shader->GetResourceTable().GetResourceType("GlobalUBO"));
    UniformBufferContent global(globalBlock);
    global.SetParameter("viewPos", vec3(0), ShaderFundamentalType::Float3);
    for (const char *name : {"viewMatrix", "projectionMatrix", "viewProjectionMatrix", "previousViewProjectionMatrix", "previousViewMatrix"})
        global.SetParameter(name, mat4(1), ShaderFundamentalType::Mat4);
    auto globalBuffer = GlobalRHICmdList->CreateBuffer({.size = globalBlock->GetSize(),
        .usages = BufferUsageFlags::UniformBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Static}, global.GetData().Data<uint8>());
    parameters->SetParameter("jitterDelta", vec4(0), ShaderFundamentalType::Float4);
    std::vector<vec4> temporalHistory(w*h, vec4(0));
    float temporalMinimum = 1.0f, temporalMaximum = 0.0f;
    for (uint32 test = 0; test < 61; ++test)
    {
        const uint32 temporalFrame = test >= 37 ? test - 37 : test >= 13 ? test - 13 : 0;
        const vec2 jitter(Halton(temporalFrame % 8 + 1, 2)-0.5f, Halton(temporalFrame % 8 + 1, 3)-0.5f);
        const uint32 previousFrame = temporalFrame ? temporalFrame-1 : 0;
        const vec2 oldJitter(Halton(previousFrame % 8 + 1,2)-0.5f, Halton(previousFrame % 8 + 1,3)-0.5f);
        std::vector<vec4> colors(w*h), positions(w*h, vec4(0,0,-2,1)), velocities(w*h, vec4(0,0,2,1)), old(w*h);
        for (uint32 y = 0; y < h; ++y)
            for (uint32 x = 0; x < w; ++x)
            {
                colors[y*w+x] = vec4(vec3(x == 4 ? 0.2f : 0.8f), 1);
                old[y*w+x] = vec4(vec3(test == 4 || test == 9 ? float(x)/8 : 0.5f), 2);
                if (test == 2) velocities[y*w+x].z = 9;
                if (test == 3) velocities[y*w+x].x = 3;
                if (test == 4) velocities[y*w+x].x = 1.0f/w;
                if (test == 5) velocities[y*w+x].w = 0;
                if (test == 6 || test == 7 || test == 9) velocities[y*w+x] = vec4(test == 9 ? 1.0f/w : 0,0,-1,2);
                if (test == 6 || test == 8 || test == 9) old[y*w+x].w = -1;
                if (test == 10)
                {
                    velocities[y*w+x].x = 0.5f/w;
                    if (x == 3) old[y*w+x].w = -1;
                }
                if (test == 12) velocities[y*w+x].x = 0.5f/w;
                if (test >= 13)
                {
                    // 用实际 Halton 序列对解析定义的静止轮廓进行点采样，
                    // 并将每帧 GPU 输出作为下一帧的历史输入，
                    // 而不是每次独立上传历史图像进行测试。
                    const bool foreground = float(x)+0.5f-jitter.x > 4.5f;
                    colors[y*w+x] = vec4(vec3(foreground ? 0.8f : 0.2f), 1);
                    velocities[y*w+x] = vec4((jitter-oldJitter)/vec2(w,h), foreground ? 2.0f : -1.0f, foreground ? 1.0f : 2.0f);
                    // 第二轮序列使用真正的空白 GBuffer，不依赖其他 Pass 填写背景运动信息。
                    if (test >= 37 && !foreground)
                    {
                        positions[y*w+x] = vec4(0);
                        velocities[y*w+x] = vec4(0);
                    }
                    old[y*w+x] = temporalHistory[y*w+x];
                }
            }
        auto upload = [&](std::vector<vec4> &data)
        {
            auto desc = HistoryDesc(w,h);
            desc.format = ImageFormat::RGBA32F;
            desc.usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload;
            return GlobalRHICmdList->CreateTexture(desc, Buffer(reinterpret_cast<uint8 *>(data.data()), data.size()*sizeof(vec4)));
        };
        auto current = upload(colors), position = upload(positions), motion = upload(velocities), previous = upload(old);
        auto target = GlobalRHICmdList->CreateTexture(HistoryDesc(w,h));
        parameters->SetParameter("historyValid", uint32(test != 0 && test != 11 && test != 13 && test != 37), ShaderFundamentalType::UInt);
        // 即使相机静止，物体内部的深度不匹配也不是轮廓覆盖率变化，
        // 仍然必须剔除对应历史（测试 2 和 7）。
        parameters->SetParameter("stationaryCamera", uint32(test >= 13 || test == 2 || test == 7), ShaderFundamentalType::UInt);
        parameters->SetParameter("jitterDelta", test >= 13 ? vec4(jitter-oldJitter,jitter) : test == 11 ? vec4(0,0,0.25f,0) :
            test == 12 ? vec4(0.5f,0,0,0) : vec4(0), ShaderFundamentalType::Float4);
        auto uniform = parameterPool->Acquire();
        GlobalRHICmdList->UpdateUniformBuffer(uniform.get(), parameters->GetData());
        RenderGraph graph;
        auto import = [&](const char *name, Ref<RHITexture> texture)
        { return graph.ImportTexture(name, texture, RHITextureState::ShaderReadCompute(), RHITextureState::ShaderReadCompute()); };
        const auto c = import("Current",current), p = import("Position",position), m = import("Motion",motion),
                   o = import("Previous",previous), out = import("Output",target);
        graph.AddPass("TAA.Validation",
            [=](RenderGraph &rg)
            {
                for (auto input : {c,p,m,o}) rg.Read(input, RenderGraphTextureUsage::ShaderResourceCompute);
                rg.Write(out, RenderGraphTextureUsage::UnorderedAccess);
            },
            [=](RenderGraph &rg)
            {
                GlobalRHICmdList->BindComputePipeline(pipeline.get());
                pipeline->SetUniformBuffer("uGlobal", globalBuffer.get()); pipeline->SetUniformBuffer("uTAA", uniform.get());
                pipeline->SetTexture("uCurrent", rg.GetTexture(c)); pipeline->SetTexture("uPosition", rg.GetTexture(p));
                pipeline->SetTexture("uMotion", rg.GetTexture(m)); pipeline->SetTexture("uHistory", rg.GetTexture(o));
                pipeline->SetStorageTexture("uOutput", rg.GetTexture(out));
                GlobalRHICmdList->Dispatch(2,1,1);
            });
        RenderGraphTextureReadback readback("TAA.Validation");
        readback.EnqueueCopy(graph, out, {.width=w, .height=h}, w*h*8);
        graph.Execute(*GlobalRHICmdList);
        auto submission = GlobalRHICmdList->Submit().submission;
        parameterPool->OnSubmitted(submission); readback.OnSubmitted(submission);
        GlobalRHI->WaitForSubmission(submission);
        const auto results = readback.PollCompleted();
        if (results.size() != 1) Log::Fatal("TAA readback incomplete");
        const auto *half = results.front().data.Data<uint16>();
        auto unpack = [&](uint32 index) { return glm::unpackHalf2x16(uint32(half[index])).x; };
        const float expected = test == 11 ? 0.35f : test == 10 ? 0.46625f :
            test == 1 || test == 6 || test == 12 ? 0.47f : test == 4 || test == 9 ? 0.353125f : 0.2f;
        const float expectedDepth = test == 6 || test == 7 || test == 9 ? -1.0f : 2.0f;
        if (test < 13 && (std::abs(unpack((2*w+4)*4) - expected) > 0.002f || std::abs(unpack((2*w+4)*4+3) - expectedDepth) > 0.002f))
            Log::Fatal("TAA reprojection/history rejection mismatch");
        for (uint32 i = 0; i < w*h*4; ++i)
            if (!std::isfinite(unpack(i))) Log::Fatal("TAA returned non-finite output");
        if (test >= 13)
        {
            for (uint32 i=0; i<w*h; ++i)
                temporalHistory[i] = vec4(unpack(i*4),unpack(i*4+1),unpack(i*4+2),unpack(i*4+3));
            if (temporalFrame >= 16)
            {
                temporalMinimum = std::min(temporalMinimum, unpack((2*w+4)*4));
                temporalMaximum = std::max(temporalMaximum, unpack((2*w+4)*4));
            }
            Log::Info("TAA stationary silhouette frame={} center={}", temporalFrame, unpack((2*w+4)*4));
        }
        else Log::Info("TAA GPU validation test={} center={} passed", test, unpack((2*w+4)*4));
    }
    Log::Info("TAA stationary silhouette temporal range={}", temporalMaximum-temporalMinimum);
    if (temporalMaximum-temporalMinimum > 0.08f)
        Log::Fatal("TAA stationary silhouette flickers under camera jitter");
    ValidateTemporalAAHistoryGPU();
}
}
