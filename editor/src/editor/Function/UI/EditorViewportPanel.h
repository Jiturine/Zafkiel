#pragma once

#include "Function/UI/CompoundWidget.h"
#include "Function/UI/Image.h"
#include "Function/Render/Camera.h"
#include "Function/Render/RenderScene.h"

namespace Zafkiel
{
// 主线程准备快照，渲染线程绘制，提交后再在主线程处理结果。
// 宿主只调度视口，不需要了解各面板的场景绘制和拾取细节。
class EditorViewportPanel : public CompoundWidget
{
  public:
    virtual Camera &GetCamera() = 0;
    virtual Ref<Image> GetViewport() const = 0;
    virtual void CaptureFrame() { frameCamera = GetCamera(); }
    virtual Ref<RHITexture> RenderScene(RenderSceneHandle scene, bool visible) = 0;
    virtual void OnSubmitted(RHISubmissionId submission) {}
    virtual void ProcessReadbacks() {}
    virtual void ReleaseRenderResources() = 0;

  protected:
    // 仅由 CaptureFrame 写入；渲染任务结束前主线程不再修改。
    Camera frameCamera;
};
}
