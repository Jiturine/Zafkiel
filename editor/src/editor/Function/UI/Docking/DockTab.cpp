#include "editor/Function/UI/Docking/DockTab.h"
#include "editor/Function/UI/Docking/DockTabBar.h"
#include "editor/Function/UI/EditorTheme.h"
#include "Function/UI/Panel.h"


namespace Zafkiel
{

Ref<DockTabBar> DockTab::GetParent() const
{
    return parentTabBar.Lock();
}

void DockTab::Construct(const std::string &titleStr)
{
    this->tabTitleStr = titleStr;
    StyledButton::Construct(ButtonClickMethod::DownAndUp, nullptr, EditorStyleNames::DockTabInactive);
    tabTitle = CreateWidget<StyledText>(tabTitleStr, EditorStyleNames::DockTabText);
    closeButton = CreateWidget<StyledButton>(ButtonClickMethod::DownAndUp, nullptr, EditorStyleNames::DockTabClose);
    closeButton->SetContent(SingleWidgetSlot().SetHorizontalAlignmentRule(HorizontalAlignmentRule::Center)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)[CreateWidget<StyledText>("×", EditorStyleNames::DockTabText)]);
    closeButton->SetOnClicked([this] { RequestClose(); return Reply::Handled(); });
    auto layout = CreateWidget<Panel>();
    layout->SetLayoutRule(LayoutRule::Horizontal)->SetSpace({.horizontal = 8.0f});
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)[tabTitle]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)[closeButton]);
    SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[layout]);
}

void DockTab::RequestClose()
{
    if (onClose) onClose();
    else if (auto bar = GetParent()) bar->CloseTab(this);
}

void DockTab::SetActive(bool active)
{
    SetStyleName(active ? EditorStyleNames::DockTabActive : EditorStyleNames::DockTabInactive);
}

Reply DockTab::OnMouseButtonDown(WidgetGeometry widgetGeometry, PointerEvent &event)
{
    if (event.GetEffectingButton() != MouseButton::Left) return Reply::Unhandled();
    if (Ref<DockTabBar> tabBar = GetParent())
        tabBar->BringTabToFront(this);
    return Reply::Handled().DetectDrag(this, event.GetEffectingButton());
}

Reply DockTab::OnDragDetected(WidgetGeometry widgetGeometry, PointerEvent &event, vec2 startPosition)
{
    if (!parentTabBar)
    {
        Log::Error("DockTab doesn't have parent DockTabBar!");
        return Reply::Unhandled();
    }

    vec2 tabGrabOffset = startPosition - widgetGeometry.position;
    vec2 tabGrabOffsetFraction = vec2(
        std::clamp(tabGrabOffset.x / widgetGeometry.size.x, 0.0f, 1.0f),
        std::clamp(tabGrabOffset.y / widgetGeometry.size.y, 0.0f, 1.0f)
    );

    return parentTabBar->StartDraggingTab(this, tabGrabOffsetFraction, event);
}

}
