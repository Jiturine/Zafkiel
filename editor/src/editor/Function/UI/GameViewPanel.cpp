#include "editor/Function/UI/GameViewPanel.h"
#include "editor/Function/UI/EditorTheme.h"
#include "Function/UI/Panel.h"
#include "Function/UI/StyledButton.h"
#include "Function/UI/StyledText.h"
#include "Function/UI/UISystem.h"
#include "Function/Render/Renderer.h"

namespace Zafkiel
{
namespace
{
class GameImage : public Image
{
  public:
    Reply OnMouseButtonDown(WidgetGeometry, PointerEvent &) override
    {
        return Reply::Handled().SetKeyboardFocus(this);
    }
    Reply OnKeyDown(WidgetGeometry, KeyEvent &event) override
    {
        if (event.GetKeyCode() != KeyCode::Escape) return Reply::Unhandled();
        return Reply::Handled().ClearKeyboardFocus();
    }
};
}

void GameViewPanel::Construct(std::function<void()> start, std::function<void()> stop)
{
    viewport = CreateWidget<GameImage>();
    viewport->SetFlipTextureY(true);
    placeholder = CreateWidget<StyledText>("场景未运行", EditorStyleNames::Placeholder);
    auto makeButton = [](const char *text, const char *style, std::function<void()> action) {
        auto button = CreateWidget<StyledButton>(ButtonClickMethod::DownAndUp, nullptr, style);
        button->SetContent(SingleWidgetSlot().SetHorizontalAlignmentRule(HorizontalAlignmentRule::Center)
            .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)[CreateWidget<StyledText>(text, EditorStyleNames::PanelText)]);
        button->SetOnClicked([action = MoveTemp(action)] { if (action) action(); return Reply::Handled(); });
        return button;
    };
    startButton = makeButton("启动", EditorStyleNames::PlayButton, MoveTemp(start));
    stopButton = makeButton("停止", EditorStyleNames::StopButton, MoveTemp(stop));
    auto toolbar = CreateWidget<Panel>();
    toolbar->SetLayoutRule(LayoutRule::Horizontal)->SetPadding({.left = 6, .right = 6, .top = 4, .bottom = 4})
        ->SetSpace({.horizontal = 6});
    toolbar->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[startButton]);
    toolbar->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[stopButton]);
    layout = CreateWidget<Panel>();
    layout->SetLayoutRule(LayoutRule::Vertical);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[toolbar]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Center)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)[placeholder]);
    SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[layout]);
    SetCanStart(false);
    stopButton->SetEnabled(false);
}

void GameViewPanel::SetCanStart(bool value) { startButton->SetEnabled(value); }

Ref<RHITexture> GameViewPanel::RenderScene(RenderSceneHandle scene, bool visible)
{
    const auto size = viewport->GetPaintGeometry().size;
    if (!hasPicture || !scene || !visible || size.x < 1 || size.y < 1) return nullptr;
    frameCamera.SetViewportSize(static_cast<uint32>(size.x), static_cast<uint32>(size.y));
    auto output = Renderer::Instance().RenderScene(scene, frameCamera);
    viewport->SetTexture(output.color);
    return output.color;
}

void GameViewPanel::ReleaseRenderResources() { viewport->SetTexture(nullptr); }

void GameViewPanel::Update(World *world, bool running)
{
    stopButton->SetEnabled(running);
    startButton->SetEnabled(world && !running);
    MainCameraStatus status = MainCameraStatus::Missing;
    if (running && world)
    {
        const auto size = viewport->GetPaintGeometry().size;
        status = UpdateSceneMainCamera(*world, camera, mainCamera,
            std::max(1.0f, size.x), std::max(1.0f, size.y));
    }
    else mainCamera = UUID{0};
    const bool picture = running && status == MainCameraStatus::Ready;
    if (!picture) mainCamera = UUID{0};
    if (picture != hasPicture)
    {
        hasPicture = picture;
        layout->GetChild(1).widget = picture ? Ref<Widget>(viewport) : Ref<Widget>(placeholder);
        layout->GetChild(1).horizontalAlignmentRule = picture ? HorizontalAlignmentRule::Fill : HorizontalAlignmentRule::Center;
        layout->GetChild(1).verticalAlignmentRule = picture ? VerticalAlignmentRule::Fill : VerticalAlignmentRule::Center;
    }
    if (!picture)
        placeholder->SetText(running ? DescribeMainCameraStatus(status) : "场景未运行");
}
}
