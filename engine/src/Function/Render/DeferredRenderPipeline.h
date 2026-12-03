#pragma once

#include "Function/Render/RenderPipeline.h"
#include "Function/Render/Passes/GeometryPass.h"
#include "Function/Render/Passes/ShadowPass.h"
#include "Function/Render/Passes/ShadingPass.h"
#include "Function/Render/Passes/PostProcessingPass.h"

namespace Zafkiel
{
class DeferredRenderPipeline final : public RenderPipeline
{
  public:
    explicit DeferredRenderPipeline(RenderGraphResourcePool &resourcePool);
    ~DeferredRenderPipeline() override;
    SceneRenderOutputs Render(RenderSceneHandle sceneID, const RenderScene &scene, const Camera &camera,
                              const SceneRenderOptions &options) override;
    void OnSubmitted(RHISubmissionId submission) override;
    void ReleaseScene(RenderSceneHandle scene) override;
    void ReleaseCamera(CameraID camera) override;

  private:
    struct ViewState;
    // 相机和场景共同确定历史，避免同一相机观察不同场景时相互覆盖。
    std::map<std::pair<RenderSceneHandle, CameraID>, std::shared_ptr<ViewState>> views;
    GeometryPass geometry;
    ShadowPass shadow;
    ShadingPass shading{&shadow};
    PostProcessingPass postProcessing;
    Ref<UniformBufferContent> globals;
    Ref<DynamicUniformBufferContent> objects;
    Scope<SubmissionBufferPool> globalPool, objectPool;
    uint32 objectCapacity = 0;
};
}
