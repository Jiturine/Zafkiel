#pragma once

#include "Function/Render/Camera.h"
#include "Function/Render/RenderScene.h"
#include "Function/RHI/RHIResources.h"
#include <span>

namespace Zafkiel
{
class RenderGraph;
class RenderGraphResourcePool;
class RenderGraphTextureReadback;

enum class SceneRenderOutput : uint8
{
    None = 0,
    Color = 1 << 0,
    EntityID = 1 << 1,
    Depth = 1 << 2,
    Motion = 1 << 3,
    Albedo = 1 << 4,
};
ENUM_CLASS_FLAGS(SceneRenderOutput)

struct SceneTextureReadback
{
    // source 单选；提交后由调用方为 destination 调用 OnSubmitted，再异步轮询结果。
    SceneRenderOutput source = SceneRenderOutput::EntityID;
    RenderGraphTextureReadback *destination = nullptr;
    RHITextureToBufferCopyRegion region;
    uint32 byteSize = 0;
    uint64 userToken = 0;
};

struct SceneRenderOptions
{
    // 颜色始终返回；其他纹理仅在明确需要跨图使用时导出。
    SceneRenderOutput exportOutputs = SceneRenderOutput::None;
    // 仅在本次调用内读取，在场景图尾部录制拷贝，不等待 GPU。
    std::span<const SceneTextureReadback> readbacks;
    // 编辑器检查材质时，使用基础色代替直接光照，仍经过时序处理和显示转换。
    bool unlit = false;
};

struct SceneRenderOutputs
{
    // 跨图交接状态统一为 ShaderReadGraphics，消费者图结束时应恢复该状态。
    Ref<RHITexture> color, entityID, depth, motion, albedo;
};

// 具体管线自行构图并录制命令，GPU 提交和资源池由 Renderer 统一协调。
class RenderPipeline
{
  public:
    explicit RenderPipeline(RenderGraphResourcePool &resourcePool) : resourcePool(resourcePool)
    {
    }
    virtual ~RenderPipeline() = default;
    virtual SceneRenderOutputs Render(RenderSceneHandle sceneID, const RenderScene &scene,
                                      const Camera &camera, const SceneRenderOptions &options) = 0;
    virtual void OnSubmitted(RHISubmissionId submission) = 0;
    virtual void ReleaseScene(RenderSceneHandle scene) = 0;
    virtual void ReleaseCamera(CameraID camera) = 0;

  protected:
    RenderGraphResourcePool &resourcePool;
};
}
