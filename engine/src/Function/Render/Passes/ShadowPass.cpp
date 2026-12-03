#include "Function/Render/Passes/ShadowPass.h"
#include "Function/Render/Renderer.h"
#include "Function/RHI/RHI.h"
#include "Function/RHI/RHICommandList.h"
#include "Resource/AssetManager.h"
#include "Resource/MeshAsset.h"

namespace Zafkiel
{
constexpr uint32 shadowMapSize = 2048;

ShadowPass::ShadowPass()
{
    vertexShader = GlobalRHI->CreateVertexShader("assets/shaders/ShadowVS.glsl");
    if (vertexShader->GetVertexInput().stride != sizeof(MeshVertex))
        Log::Fatal("Shadow vertex input stride does not match MeshVertex");

    fragmentShader = GlobalRHI->CreateFragmentShader("assets/shaders/ShadowFS.glsl");

    RHIGraphicsPipelineDesc pipelineDesc
    {
        .shaders = { vertexShader.get(), fragmentShader.get() },
        .primitiveTopology = PrimitiveTopology::Triangles,
        .cullMode = CullMode::None,
        .frontFace = FrontFace::CounterClockWise,
        .polygonMode = PolygonMode::Fill,
        .depthTest = true,
        .renderTargetDesc
        {
            .depthStencilAttachmentDesc = RenderTargetDesc::DepthStencilAttachmentDesc
            {
                .format = ImageFormat::DEPTH32F,
                .sampleCount = 1,
            }
        }
    };
    pipeline = GlobalRHI->CreateGraphicsPipeline(pipelineDesc);
    const std::array<uint8, 4> white{255, 255, 255, 255};
    defaultWhiteTexture = GlobalRHICmdList->CreateTexture(
        {.width = 1, .height = 1, .format = ImageFormat::RGBA8,
         .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload,
         .initialState = RHITextureState::ShaderReadGraphics()}, Buffer(white.data(), 4));

    auto &uniformBufferType = vertexShader->GetResourceTable().customResourceTypes["ShadowUBO"].As<ShaderReflection::UniformBlock>();
    uShadowContent = CreateRef<UniformBufferContent>(&uniformBufferType);

    RHIBufferDesc uniformBufferDesc
    {
        .size = uniformBufferType.GetSize(),
        .usages = BufferUsageFlags::UniformBuffer | BufferUsageFlags::Dynamic | BufferUsageFlags::CPUAccessible,
    };
    uniformBufferPool = CreateScope<SubmissionBufferPool>(uniformBufferDesc);

}

RHITextureDesc ShadowPass::GetTargetDesc()
{
    return {
        .width = shadowMapSize,
        .height = shadowMapSize,
        .format = ImageFormat::DEPTH32F,
        .usages = ImageUsageFlags::DepthAttachment | ImageUsageFlags::Sampled,
        .initialState = RHITextureState::Undefined(),
        .wrap = TextureWrap::Clamp,
        .filter = TextureFilter::Nearest,
        .sampleCount = 1,
    };
}

void ShadowPass::OnSubmitted(RHISubmissionId submission)
{
    uniformBufferPool->OnSubmitted(submission);
    currentUniformBuffer = nullptr;
}

void ShadowPass::Render(const RenderFrameData &frameData, RHITexture *target)
{
    if (!target) Log::Fatal("ShadowPass requires a render target");
    RHIRenderPassInfo beginInfo
    {
        .depthStencilAttachment = RHIRenderPassInfo::DepthStencilAttachmentInfo
        {
            .texture = target,
            .clearValue = {.floatValue = 1.0f },
            .initialState = RHITextureState::DepthStencilWrite(),
            .finalState = RHITextureState::DepthStencilWrite(),
        }
    };
    GlobalRHICmdList->BeginRenderPass(beginInfo);

    GlobalRHICmdList->BindGraphicsPipeline(pipeline.get());

    const vec3 lightDirection = glm::normalize(frameData.directionalLight.direction);
    vec3 up = std::abs(glm::dot(lightDirection, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.99f
                  ? vec3(1, 0, 0) : vec3(0, 1, 0);
    mat4 lightView = Maths::LookAt(vec3(0), lightDirection, up);
    glm::vec3 lightMin(std::numeric_limits<float>::max()), lightMax(-std::numeric_limits<float>::max());
    // 当前单张阴影图覆盖所有投影物体的完整包围盒。
    // 不假定模型以米为单位，也不排除相机视野外仍可能投下阴影的物体。
    // 包围盒缓存在不可变的 MeshAsset 中，每帧每个物体只需变换八个角点。
    for (const auto &object : frameData.renderables)
    {
        auto asset = AssetManager::Instance().GetAsset(object.meshAssetHandle).As<MeshAsset>();
        const auto &minimum = asset->GetBoundsMin();
        const auto &maximum = asset->GetBoundsMax();
        const mat4 transform = lightView * object.modelMatrix;
        for (uint32 corner = 0; corner < 8; ++corner)
        {
            const glm::vec3 point = glm::vec3(transform * vec4(
                corner & 1 ? maximum.x : minimum.x,
                corner & 2 ? maximum.y : minimum.y,
                corner & 4 ? maximum.z : minimum.z, 1));
            lightMin = glm::min(lightMin, point); lightMax = glm::max(lightMax, point);
        }
    }
    if (frameData.renderables.empty()) { lightMin = glm::vec3(-1); lightMax = glm::vec3(1); }
    const glm::vec3 extent = lightMax - lightMin;
    const glm::vec3 center = (lightMin + lightMax) * 0.5f;
    const float radius = std::max(std::max(extent.x, extent.y) * 0.505f, 0.01f);
    const float worldTexel = 2.0f * radius / shadowMapSize;
    const float zPadding = std::max(extent.z * 0.01f, 0.01f);
    const float depthRange = extent.z + 2.0f * zPadding;
    lightView[3].x = -std::round(center.x / worldTexel) * worldTexel;
    lightView[3].y = -std::round(center.y / worldTexel) * worldTexel;
    // 右手系光源视图沿 -Z 观察：调整光源位置，让最近的投影物体位于近裁剪面之后。
    lightView[3].z = -lightMax.z - zPadding;
    mat4 lightProj = Maths::Ortho(-radius, radius, -radius, radius, 0, depthRange);
    lightViewProj = lightProj * lightView;
    uShadowContent->SetParameter("lightViewProjection", lightViewProj, ShaderFundamentalType::Mat4);
    uShadowContent->SetParameter("lightDirection", lightDirection, ShaderFundamentalType::Float3);
    uShadowContent->SetParameter("lightIntensity", frameData.directionalLight.intensity, ShaderFundamentalType::Float);
    uShadowContent->SetParameter("lightColor", frameData.directionalLight.color, ShaderFundamentalType::Float3);
    const float shadowNdcMinZ = Maths::GetAPI() == GraphicsAPI::Vulkan ? 0.0f : -1.0f;
    uShadowContent->SetParameter("shadowNdcMinZ", shadowNdcMinZ, ShaderFundamentalType::Float);
    uShadowContent->SetParameter("shadowWorldTexel", worldTexel, ShaderFundamentalType::Float);
    uShadowContent->SetParameter("shadowDepthRange", depthRange, ShaderFundamentalType::Float);
    currentUniformBuffer = uniformBufferPool->Acquire();
    GlobalRHICmdList->UpdateUniformBuffer(currentUniformBuffer.get(), uShadowContent->GetData());
    pipeline->SetUniformBuffer(ShaderStage::Vertex, "uShadow", currentUniformBuffer.get());

    for (auto renderable : frameData.renderables)
    {
        pipeline->SetDynamicOffsetIndex(ShaderStage::Vertex, "uMeshObject", renderable.index);

        auto mesh = Renderer::Instance().GetOrCreateMesh(renderable.meshAssetHandle);
        auto material = Renderer::Instance().GetOrCreateMaterial(renderable.materialAssetHandle,
            CreatePBRMaterialDesc(fragmentShader));
        pipeline->SetUniformBuffer(ShaderStage::Fragment, "uMaterial", material->GetUniformBuffer("uMaterial"));
        auto *diffuse = material->GetTexture("uDiffuseTexture");
        pipeline->SetTexture(ShaderStage::Fragment, "uDiffuseTexture", diffuse ? diffuse : defaultWhiteTexture.get());

        GlobalRHICmdList->DrawIndexed(mesh->GetVertexBuffer().get(), mesh->GetIndexBuffer().get());
    }

    GlobalRHICmdList->EndRenderPass();
}

}
