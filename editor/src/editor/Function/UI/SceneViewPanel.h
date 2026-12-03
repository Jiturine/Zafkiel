#pragma once

#include "editor/Function/UI/EditorViewportPanel.h"
#include "editor/Function/Render/EditorCamera.h"
#include "editor/Function/UI/TransformGizmo.h"

namespace Zafkiel
{
class RenderGraphTextureReadback;
class World;
class StyledText;

class SceneViewPanel : public EditorViewportPanel
{
  public:
    struct PickRequest { uint64 token; vec2 uv; };
    SceneViewPanel();
    ~SceneViewPanel() override;
    void Construct(std::function<void(vec2)> onPick = {}, std::function<void(const mat4 &)> onTransform = {},
                   std::function<void(uint64, RenderSceneHandle, uint32)> onPickComplete = {});
    void SetHasScene(bool hasScene);
    void Update(float timestep, std::optional<mat4> selectedTransform);
    void InitializeCamera(World &world);
    bool FrameEntity(World &world, UUID entity);
    void SetUnlitPreview(bool value) { if (unlitPreview != value) camera.MarkCut(); unlitPreview = value; }
    bool IsUnlitPreview() const { return unlitPreview; }
    EditorCamera &GetCamera() override { return camera; }
    Ref<Image> GetViewport() const override { return viewport; }
    Ref<TransformGizmo> GetGizmo() const { return viewport; }
    void RequestPick(uint64 token, vec2 uv) { latestPickToken = token; pendingPick = PickRequest{token, uv}; }
    uint64 GetLatestPickToken() const { return latestPickToken; }
    void InvalidatePicking() { pendingPick.reset(); latestPickToken = 0; viewport->OnMouseCaptureLost(); }
    void CaptureFrame() override;
    Ref<RHITexture> RenderScene(RenderSceneHandle scene, bool visible) override;
    void OnSubmitted(RHISubmissionId submission) override;
    void ProcessReadbacks() override;
    // 由宿主排入渲染线程，不能由 Widget 析构时偷偷操作 RHI。
    void ReleaseRenderResources() override;
    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &draws,
                                WidgetGeometryList &geometries, uint32 layer) override;

  private:
    EditorCamera camera;
    Ref<TransformGizmo> viewport;
    Ref<Widget> viewportBox, placeholder;
    Ref<Widget> sceneContent;
    std::optional<mat4> selectedTransform;
    mat4 displayProjection{1.0f}, displayView{1.0f};
    Scope<RenderGraphTextureReadback> readback;
    std::optional<PickRequest> pendingPick, framePick;
    struct PickResult { uint64 token; RenderSceneHandle scene; uint32 entity; };
    std::vector<PickResult> completedPicks;
    std::function<void(uint64, RenderSceneHandle, uint32)> onPickComplete;
    RenderSceneHandle readbackScene = 0;
    uint64 latestPickToken = 0;
    bool hasScene = false;
    bool unlitPreview = false, frameUnlitPreview = false;
};
}
