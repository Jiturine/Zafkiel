#pragma once

#include "editor/Function/UI/EditorViewportPanel.h"
#include "Function/UI/StyledButton.h"
#include "Function/UI/StyledText.h"
#include "Function/UI/Panel.h"
#include "Function/Scene/SceneCamera.h"

namespace Zafkiel
{
class StyledButton;
class StyledText;
class Panel;

class GameViewPanel : public EditorViewportPanel
{
  public:
    void Construct(std::function<void()> start = {}, std::function<void()> stop = {});
    void Update(World *world, bool running);
    void SetCanStart(bool value);
    Camera &GetCamera() override { return camera; }
    Ref<Image> GetViewport() const override { return viewport; }
    Ref<RHITexture> RenderScene(RenderSceneHandle scene, bool visible) override;
    void ReleaseRenderResources() override;
    Ref<StyledButton> GetStartButton() const { return startButton; }
    Ref<StyledButton> GetStopButton() const { return stopButton; }
    bool HasPicture() const { return hasPicture; }

  private:
    Camera camera;
    UUID mainCamera{0};
    Ref<Image> viewport;
    Ref<StyledText> placeholder;
    Ref<StyledButton> startButton, stopButton;
    Ref<Panel> layout;
    bool hasPicture = false;
};
}
