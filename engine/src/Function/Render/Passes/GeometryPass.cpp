#include "Function/Render/Passes/GeometryPass.h"
#include "Function/Render/Renderer.h"
#include "Function/Scene/Components.h"
#include "Resource/AssetManager.h"
#include "Resource/MaterialAsset.h"

namespace Zafkiel
{

GeometryPass::GeometryPass()
{
    vertexShader = GlobalRHI->CreateVertexShader("assets/shaders/GBufferVS.glsl");

    fragmentShader = GlobalRHI->CreateFragmentShader("assets/shaders/GBufferFS.glsl");

    RHIGraphicsPipelineDesc pipelineDesc
    {
        .shaders = { vertexShader.get(), fragmentShader.get() },
        .primitiveTopology = PrimitiveTopology::Triangles,
        .cullMode = CullMode::None,
        .frontFace = FrontFace::CounterClockWise,
        .depthTest = true,
        .renderTargetDesc
        {
            .colorAttachmentDescs
            {
                { // 世界空间位置（gPosition）
                    .format = ImageFormat::RGBA16F,
                    .sampleCount = 1
                },
                { // 世界空间法线（gNormal）
                    .format = ImageFormat::RGBA16F,
                    .sampleCount = 1
                },
                { // 基础颜色（gAlbedo）
                    .format = ImageFormat::RGBA8,
                    .sampleCount = 1
                },
                { // 金属度（gMetalness）
                    .format = ImageFormat::R8,
                    .sampleCount = 1
                },
                { // 粗糙度（gRoughness）
                    .format = ImageFormat::R8,
                    .sampleCount = 1
                },
                { // 用于拾取的实体标识（gEntityID）
                    .format = ImageFormat::R32UI,
                    .sampleCount = 1
                },
                {.format = ImageFormat::RGBA16F, .sampleCount = 1}, // 纹理坐标空间速度、上一帧深度、有效标记
            },
            .depthStencilAttachmentDesc = RenderTargetDesc::DepthStencilAttachmentDesc
            {
                .format = ImageFormat::DEPTH32F,
                .sampleCount = 1,
            }
        }
    };

    pbrPipeline = GlobalRHI->CreateGraphicsPipeline(pipelineDesc);

    const RHITextureDesc fallbackTextureDesc{
        .width = 1,
        .height = 1,
        .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload,
        .initialState = RHITextureState::ShaderReadGraphics(),
    };
    auto createFallbackTexture = [&](std::array<uint8, 4> color)
    {
        return GlobalRHICmdList->CreateTexture(
            fallbackTextureDesc, Buffer(color.data(), static_cast<uint32>(color.size())));
    };
    defaultWhiteTexture = createFallbackTexture({255, 255, 255, 255});
    defaultBlackTexture = createFallbackTexture({0, 0, 0, 255});
    defaultNormalTexture = createFallbackTexture({128, 128, 255, 255});

}

GeometryPassTargetDescs GeometryPass::GetTargetDescs(uint32 width, uint32 height)
{
    const auto color = [=](ImageFormat format)
    {
        return RHITextureDesc{
            .width = width, .height = height, .format = format,
            .usages = ImageUsageFlags::Sampled | ImageUsageFlags::ColorAttachment,
            .initialState = RHITextureState::Undefined(),
            .wrap = TextureWrap::Clamp, .filter = TextureFilter::Nearest,
        };
    };
    GeometryPassTargetDescs descs{
        .position = color(ImageFormat::RGBA16F),
        .normal = color(ImageFormat::RGBA16F),
        .albedo = color(ImageFormat::RGBA8),
        .metalness = color(ImageFormat::R8),
        .roughness = color(ImageFormat::R8),
        .entityID = color(ImageFormat::R32UI),
        .depth = {
            .width = width, .height = height, .format = ImageFormat::DEPTH32F,
            .usages = ImageUsageFlags::DepthAttachment | ImageUsageFlags::Sampled,
            .initialState = RHITextureState::Undefined(),
        },
    };
    descs.entityID.usages |= ImageUsageFlags::CopySource;
    descs.motion = color(ImageFormat::RGBA16F);
    descs.motion.usages |= ImageUsageFlags::CopySource;
    descs.position.usages |= ImageUsageFlags::CopySource;
    return descs;
}

void GeometryPass::PrepareResources(const RenderFrameData &frameData)
{
    const MaterialDesc pbrMaterialDesc = CreatePBRMaterialDesc(fragmentShader);

    // 构建网格和材质时可能上传静态缓冲区或纹理。
    // 当前 Vulkan 上传路径的传输命令和同步提交不能发生在活动的 RenderPass 内，
    // 因此需要在 BeginRenderPass 之前准备好 Renderer 缓存。
    for (const auto &renderable : frameData.renderables)
    {
        Renderer::Instance().GetOrCreateMesh(renderable.meshAssetHandle);
        Renderer::Instance().GetOrCreateMaterial(renderable.materialAssetHandle, pbrMaterialDesc);
    }
}

void GeometryPass::Render(const RenderFrameData &frameData, const GeometryPassTargets &physical)
{
    const MaterialDesc pbrMaterialDesc = CreatePBRMaterialDesc(fragmentShader);

    RHIRenderPassInfo renderPassInfo
    {
        .colorAttachments
        {
            {
                .texture = physical.position,
                .clearValue = { .vec4Value = vec4(0) },
                .initialState = RHITextureState::ColorAttachmentWrite(),
                .finalState = RHITextureState::ColorAttachmentWrite(),
            },
            {
                .texture = physical.normal,
                .clearValue = { .vec4Value = vec4(0, 0, 0, 1) },
                .initialState = RHITextureState::ColorAttachmentWrite(),
                .finalState = RHITextureState::ColorAttachmentWrite(),
            },
            {
                .texture = physical.albedo,
                .clearValue = { .vec4Value = vec4(0, 0, 0, 1) },
                .initialState = RHITextureState::ColorAttachmentWrite(),
                .finalState = RHITextureState::ColorAttachmentWrite(),
            },
            {
                .texture = physical.metalness,
                .clearValue = { .floatValue = 0 },
                .initialState = RHITextureState::ColorAttachmentWrite(),
                .finalState = RHITextureState::ColorAttachmentWrite(),
            },
            {
                .texture = physical.roughness,
                .clearValue = { .floatValue = 0 },
                .initialState = RHITextureState::ColorAttachmentWrite(),
                .finalState = RHITextureState::ColorAttachmentWrite(),
            },
            {
                .texture = physical.entityID,
                .clearValue = { .uintValue = (uint32)entt::null },
                .initialState = RHITextureState::ColorAttachmentWrite(),
                .finalState = RHITextureState::ColorAttachmentWrite(),
            },
            {
                .texture = physical.motion,
                .clearValue = {.vec4Value = vec4(0)},
                .initialState = RHITextureState::ColorAttachmentWrite(),
                .finalState = RHITextureState::ColorAttachmentWrite(),
            },
        },
        .depthStencilAttachment = RHIRenderPassInfo::DepthStencilAttachmentInfo
        {
            .texture = physical.depth,
            .clearValue = { .floatValue = 1.0f },
            .initialState = RHITextureState::DepthStencilWrite(),
            .finalState = RHITextureState::DepthStencilWrite(),
        }
    };

    GlobalRHICmdList->BeginRenderPass(renderPassInfo);

    GlobalRHICmdList->BindGraphicsPipeline(pbrPipeline.get());

    for (auto renderable : frameData.renderables)
    {
        pbrPipeline->SetDynamicOffsetIndex(ShaderStage::Vertex, "uMeshObject", renderable.index);

        auto mesh = Renderer::Instance().GetOrCreateMesh(renderable.meshAssetHandle);

        auto material = Renderer::Instance().GetOrCreateMaterial(renderable.materialAssetHandle, pbrMaterialDesc);

        pbrPipeline->SetUniformBuffer(ShaderStage::Fragment, "uMaterial",
                                      material->GetUniformBuffer("uMaterial"));

        auto* diffuseTex = material->GetTexture("uDiffuseTexture");
        auto* normalTex = material->GetTexture("uNormalTexture");
        auto* metalnessTex = material->GetTexture("uMetalnessTexture");
        auto* roughnessTex = material->GetTexture("uRoughnessTexture");
        const auto materialAsset = AssetManager::Instance().GetAsset(renderable.materialAssetHandle).As<MaterialAsset>();
        const bool hasSurfaceFactors = materialAsset->GetParameters().contains("SurfaceFactors");

        pbrPipeline->SetTexture(ShaderStage::Fragment, "uDiffuseTexture",
                                diffuseTex ? diffuseTex : defaultWhiteTexture.get());
        pbrPipeline->SetTexture(ShaderStage::Fragment, "uNormalTexture",
                                normalTex ? normalTex : defaultNormalTexture.get());
        pbrPipeline->SetTexture(ShaderStage::Fragment, "uMetalnessTexture",
                                metalnessTex ? metalnessTex : (hasSurfaceFactors ? defaultWhiteTexture.get() : defaultBlackTexture.get()));
        pbrPipeline->SetTexture(ShaderStage::Fragment, "uRoughnessTexture",
                                roughnessTex ? roughnessTex : defaultWhiteTexture.get());

        GlobalRHICmdList->DrawIndexed(mesh->GetVertexBuffer().get(), mesh->GetIndexBuffer().get());
    }

    GlobalRHICmdList->EndRenderPass();
}

}
