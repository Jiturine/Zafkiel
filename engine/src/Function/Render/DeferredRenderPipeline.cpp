#include "Function/Render/DeferredRenderPipeline.h"
#include "Function/RHI/RHI.h"
#include "Function/Render/RenderTarget.h"
#include "Function/Render/Passes/TemporalAAPass.h"
#include "Function/RenderGraph/RenderGraphResourcePool.h"
#include "Function/RenderGraph/RenderGraphUtils.h"

namespace Zafkiel
{
struct DeferredRenderPipeline::ViewState
{
    TemporalAAPass temporalAA;
    RenderTarget output;
    bool pending = false;
};

DeferredRenderPipeline::DeferredRenderPipeline(RenderGraphResourcePool &resourcePool)
    : RenderPipeline(resourcePool)
{
    auto *block = static_cast<ShaderReflection::UniformBlock *>(
        geometry.vertexShader->GetResourceTable().GetResourceType("GlobalUBO"));
    globals = CreateRef<UniformBufferContent>(block);
    globalPool = CreateScope<SubmissionBufferPool>(RHIBufferDesc{.size = block->GetSize(),
                                                                 .usages = BufferUsageFlags::UniformBuffer |
                                                                           BufferUsageFlags::CPUAccessible |
                                                                           BufferUsageFlags::Dynamic});
}

DeferredRenderPipeline::~DeferredRenderPipeline() = default;

void DeferredRenderPipeline::ReleaseScene(RenderSceneHandle scene)
{
    std::erase_if(views, [scene](const auto &entry) {
        if (entry.first.first != scene)
            return false;
        GlobalRHICmdList->DeferRelease([state = entry.second] {});
        return true;
    });
}

void DeferredRenderPipeline::ReleaseCamera(CameraID camera)
{
    std::erase_if(views, [camera](const auto &entry) {
        if (entry.first.second != camera)
            return false;
        GlobalRHICmdList->DeferRelease([state = entry.second] {});
        return true;
    });
}

SceneRenderOutputs DeferredRenderPipeline::Render(RenderSceneHandle sceneID, const RenderScene &scene,
                                                  const Camera &camera, const SceneRenderOptions &options)
{
    if (!camera.GetViewportWidth() || !camera.GetViewportHeight())
        return {};
    RenderGraph renderGraph;
    auto &slot = views[{sceneID, camera.GetID()}];
    if (!slot)
        slot = std::make_shared<ViewState>();
    auto state = slot;
    if (state->pending)
        Log::Fatal("A scene/camera pair can only render once per Renderer frame");
    RenderFrameData frameData{.viewMatrix = camera.GetViewMatrix(),
                              .projectionMatrix = camera.GetProjectionMatrix(),
                              .cameraPos = camera.GetPosition(),
                              .directionalLight = scene.GetLight(),
                              .renderables = scene.GetRenderables()};
    const uint32 targetWidth = camera.GetViewportWidth(), targetHeight = camera.GetViewportHeight();
    auto *geometryPass = &geometry;
    auto *shadowPass = &shadow;
    auto *shadingPass = &shading;
    auto *temporalAAPass = &state->temporalAA;
    auto *postProcessingPass = &postProcessing;
    temporalAAPass->BeginFrame(frameData, camera);
    auto &globalUniformBufferContent = globals;
    globalUniformBufferContent->SetParameter("viewPos", frameData.cameraPos, ShaderFundamentalType::Float3);
    globalUniformBufferContent->SetParameter("viewMatrix", frameData.viewMatrix, ShaderFundamentalType::Mat4);
    globalUniformBufferContent->SetParameter("projectionMatrix", frameData.projectionMatrix,
                                             ShaderFundamentalType::Mat4);
    globalUniformBufferContent->SetParameter("viewProjectionMatrix",
                                             frameData.projectionMatrix * frameData.viewMatrix,
                                             ShaderFundamentalType::Mat4);
    globalUniformBufferContent->SetParameter("previousViewProjectionMatrix",
                                             temporalAAPass->PreviousViewProjection(),
                                             ShaderFundamentalType::Mat4);
    globalUniformBufferContent->SetParameter("previousViewMatrix", temporalAAPass->PreviousView(),
                                             ShaderFundamentalType::Mat4);
    auto globalUniformBuffer = globalPool->Acquire();
    GlobalRHICmdList->UpdateUniformBuffer(globalUniformBuffer.get(), globalUniformBufferContent->GetData());
    const auto count = uint32(frameData.renderables.size());
    if (!objects || objectCapacity < count)
    {
        objectCapacity = std::max(count, std::max(1u, objectCapacity * 2));
        auto *block = static_cast<ShaderReflection::UniformBlock *>(
            geometryPass->vertexShader->GetResourceTable().GetResourceType("MeshObjectUBO"));
        objects = GlobalRHI->CreateDynamicUniformBufferContent(objectCapacity, block);
        objectPool = CreateScope<SubmissionBufferPool>(
            RHIBufferDesc{.size = objects->GetData().Size<uint8>(),
                          .usages = BufferUsageFlags::UniformBuffer | BufferUsageFlags::CPUAccessible |
                                    BufferUsageFlags::Dynamic});
    }
    for (const auto &object : frameData.renderables)
    {
        objects->SetParameter(object.index, "modelMatrix", object.modelMatrix, ShaderFundamentalType::Mat4);
        objects->SetParameter(object.index, "entityID", uint32(object.entityID), ShaderFundamentalType::UInt);
        objects->SetParameter(object.index, "previousModelMatrix", temporalAAPass->PreviousModel(object),
                              ShaderFundamentalType::Mat4);
        objects->SetParameter(object.index, "previousTransformValid",
                              uint32(temporalAAPass->HasPreviousModel(object)), ShaderFundamentalType::UInt);
    }
    auto objectUniformBuffer = objectPool->Acquire();
    GlobalRHICmdList->UpdateUniformBuffer(objectUniformBuffer.get(), objects->GetData());
    const auto bindView = [globalUniformBuffer, objectUniformBuffer] {
        GlobalRHICmdList->SetStaticUniformBuffer("uGlobal", globalUniformBuffer.get());
        GlobalRHICmdList->SetStaticUniformBuffer("uMeshObject", objectUniformBuffer.get());
    };
    // 在调用方获取交换链图像之前完成同步上传，避免上传提交打乱交换链同步。
    geometryPass->PrepareResources(frameData);
    auto outputDesc = PostProcessingPass::GetOutputDesc(targetWidth, targetHeight);
    outputDesc.initialState = RHITextureState::ShaderReadGraphics();
    outputDesc.usages |= ImageUsageFlags::CopySource;
    state->output.Update(outputDesc);
    auto geometryDescs = GeometryPass::GetTargetDescs(targetWidth, targetHeight);
    if (EnumHasAnyFlags(options.exportOutputs, SceneRenderOutput::Albedo))
        geometryDescs.albedo.usages |= ImageUsageFlags::CopySource;
    for (const auto &request : options.readbacks)
    {
        if (request.source == SceneRenderOutput::Depth)
            geometryDescs.depth.usages |= ImageUsageFlags::CopySource;
        if (request.source == SceneRenderOutput::Albedo)
            geometryDescs.albedo.usages |= ImageUsageFlags::CopySource;
    }
    const RHITextureDesc shadowDesc = ShadowPass::GetTargetDesc();
    const RHITextureDesc shadingDesc = ShadingPass::GetOutputDesc(targetWidth, targetHeight);

    const auto position = renderGraph.CreateTexture("GBuffer.Position", geometryDescs.position);
    const auto normal = renderGraph.CreateTexture("GBuffer.Normal", geometryDescs.normal);
    const auto albedo = renderGraph.CreateTexture("GBuffer.Albedo", geometryDescs.albedo);
    const auto metalness = renderGraph.CreateTexture("GBuffer.Metalness", geometryDescs.metalness);
    const auto roughness = renderGraph.CreateTexture("GBuffer.Roughness", geometryDescs.roughness);
    const auto entityID = renderGraph.CreateTexture("GBuffer.EntityID", geometryDescs.entityID);
    const auto depth = renderGraph.CreateTexture("GBuffer.Depth", geometryDescs.depth);
    const auto motion = renderGraph.CreateTexture("GBuffer.Motion", geometryDescs.motion);
    const auto shadowMap = renderGraph.CreateTexture("ShadowMap", shadowDesc);
    const auto shadedColor = renderGraph.CreateTexture("ShadedColor", shadingDesc);
    const auto postProcessedColor = renderGraph.ImportTexture(
        "PostProcessedColor", state->output.GetTexture(), RHITextureState::ShaderReadGraphics(),
        RHITextureState::ShaderReadGraphics());

    renderGraph.AddPass(
        "Geometry",
        [&](RenderGraph &rg) {
            rg.Write(position, RenderGraphTextureUsage::RenderTarget);
            rg.Write(normal, RenderGraphTextureUsage::RenderTarget);
            rg.Write(albedo, RenderGraphTextureUsage::RenderTarget);
            rg.Write(metalness, RenderGraphTextureUsage::RenderTarget);
            rg.Write(roughness, RenderGraphTextureUsage::RenderTarget);
            rg.Write(entityID, RenderGraphTextureUsage::RenderTarget);
            rg.Write(depth, RenderGraphTextureUsage::DepthStencilWrite);
            rg.Write(motion, RenderGraphTextureUsage::RenderTarget);
        },
        [=, &frameData](RenderGraph &rg) {
            const GeometryPassTargets targets{rg.GetTexture(position),  rg.GetTexture(normal),
                                              rg.GetTexture(albedo),    rg.GetTexture(metalness),
                                              rg.GetTexture(roughness), rg.GetTexture(entityID),
                                              rg.GetTexture(depth),     rg.GetTexture(motion)};
            bindView();
            geometryPass->Render(frameData, targets);
        });

    renderGraph.AddPass(
        "Shadow", [&](RenderGraph &rg) { rg.Write(shadowMap, RenderGraphTextureUsage::DepthStencilWrite); },
        [=, &frameData](RenderGraph &rg) {
            bindView();
            shadowPass->Render(frameData, rg.GetTexture(shadowMap));
        });

    renderGraph.AddPass(
        "Shading",
        [&](RenderGraph &rg) {
            rg.Read(position, RenderGraphTextureUsage::ShaderResource);
            rg.Read(normal, RenderGraphTextureUsage::ShaderResource);
            rg.Read(albedo, RenderGraphTextureUsage::ShaderResource);
            rg.Read(metalness, RenderGraphTextureUsage::ShaderResource);
            rg.Read(roughness, RenderGraphTextureUsage::ShaderResource);
            rg.Read(shadowMap, RenderGraphTextureUsage::ShaderResource);

            rg.Write(shadedColor, RenderGraphTextureUsage::RenderTarget);
        },
        [=](RenderGraph &rg) {
            const ShadingPassResources resources{rg.GetTexture(position),    rg.GetTexture(normal),
                                                 rg.GetTexture(albedo),      rg.GetTexture(metalness),
                                                 rg.GetTexture(roughness),   rg.GetTexture(shadowMap),
                                                 rg.GetTexture(shadedColor)};
            bindView();
            shadingPass->Render(resources);
        });

    const auto resolvedColor =
        temporalAAPass->AddPass(renderGraph, options.unlit ? albedo : shadedColor, position, motion, globalUniformBuffer.get());
    renderGraph.AddPass(
        "PostProcessing",
        [&](RenderGraph &rg) {
            rg.Read(resolvedColor, RenderGraphTextureUsage::ShaderResourceCompute);
            rg.Write(postProcessedColor, RenderGraphTextureUsage::UnorderedAccess);
        },
        [=](RenderGraph &rg) {
            postProcessingPass->Render(rg.GetTexture(resolvedColor), rg.GetTexture(postProcessedColor));
        });

    state->pending = true;
    GlobalRHICmdList->DeferRelease([state] {});
    const std::pair<SceneRenderOutput, RenderGraphTextureHandle> outputs[] = {
        {SceneRenderOutput::Color, postProcessedColor},
        {SceneRenderOutput::EntityID, entityID},
        {SceneRenderOutput::Depth, depth},
        {SceneRenderOutput::Motion, motion},
        {SceneRenderOutput::Albedo, albedo}};
    for (const auto &[kind, handle] : outputs)
        if (kind != SceneRenderOutput::Color && EnumHasAnyFlags(options.exportOutputs, kind))
            renderGraph.Export(handle, RHITextureState::ShaderReadGraphics());
    for (const auto &request : options.readbacks)
    {
        auto found = std::find_if(std::begin(outputs), std::end(outputs),
                                  [&](const auto &item) { return item.first == request.source; });
        if (found == std::end(outputs) || !request.destination)
            Log::Fatal("Invalid scene texture readback request");
        request.destination->EnqueueCopy(renderGraph, found->second, request.region, request.byteSize,
                                         request.userToken);
    }
    renderGraph.Execute(*GlobalRHICmdList, &resourcePool);
    return {state->output.GetTexture(),
            EnumHasAnyFlags(options.exportOutputs, SceneRenderOutput::EntityID)
                ? renderGraph.GetExportedTexture(entityID)
                : nullptr,
            EnumHasAnyFlags(options.exportOutputs, SceneRenderOutput::Depth)
                ? renderGraph.GetExportedTexture(depth)
                : nullptr,
            EnumHasAnyFlags(options.exportOutputs, SceneRenderOutput::Motion)
                ? renderGraph.GetExportedTexture(motion)
                : nullptr,
            EnumHasAnyFlags(options.exportOutputs, SceneRenderOutput::Albedo)
                ? renderGraph.GetExportedTexture(albedo)
                : nullptr};
}

void DeferredRenderPipeline::OnSubmitted(RHISubmissionId submission)
{
    globalPool->OnSubmitted(submission);
    if (objectPool)
        objectPool->OnSubmitted(submission);
    shadow.OnSubmitted(submission);
    for (auto &[key, state] : views)
    {
        if (!state->pending)
            continue;
        state->temporalAA.OnSubmitted(submission);
        state->pending = false;
    }
}
}
