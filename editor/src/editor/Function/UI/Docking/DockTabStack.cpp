#include "editor/Function/UI/Docking/DockTabStack.h"
#include "editor/Function/UI/Docking/DockDragDropOperation.h"
#include "editor/Function/UI/Docking/DockSpace.h"
#include "editor/Function/UI/EditorTheme.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/StyledBox.h"
#include "Function/UI/WidgetGeometryList.h"
#include "Function/UI/UISystem.h"

namespace Zafkiel
{

void DockTabStack::Construct()
{
    content
    .SetSizeRule(SizeRule::Grow)
    [
        panel = CreateWidget<Panel>()
        ->SetLayoutRule(LayoutRule::Vertical)
        ->AddChild(
            Panel::Slot()
            .SetSizeRule(SizeRule::Auto)
            .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Fill)
            [
                CreateWidget<StyledBox>(EditorStyleNames::DockTabBar)
                ->SetContent(
                    SingleWidgetSlot()
                    .SetSizeRule(SizeRule::Grow)
                    [
                        dockTabBar = CreateRef<DockTabBar>()
                        ->SetParentStack(this)
                    ]
                )
            ]
        )
        ->AddChild(
            Panel::Slot()
            .SetSizeRule(SizeRule::Grow)
            .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Fill)
        )
    ];
    border = CreateWidget<StyledBox>(EditorStyleNames::DockPanel);
    border->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[panel]);
    content[border];
    clipping = WidgetClipping::ClipToBounds;
    tabContentSlotIndex = 1;
}

uint32 DockTabStack::GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) 
{
    // 空白和边框也必须命中面板，否则只有按钮等子控件能建立完整的拖拽事件路径。
    widgetGeometryList.AddWidgetGeometry(this, allocatedGeometry, drawElementList.GetCurrentClipState().rect, layerId);
    bool focused = false;
    if (UISystem::IsInitialized())
        for (auto widget = UISystem::Instance().GetKeyboardFocusedWidget(); widget; widget = widget->GetPaintParent())
            if (widget.get() == this) { focused = true; break; }
    border->SetStyleName(focused ? EditorStyleNames::DockPanelFocused : EditorStyleNames::DockPanel);
    uint32 maxLayerId = CompoundWidget::GenerateDrawElements(allocatedGeometry, drawElementList, widgetGeometryList, layerId);

    if (currentDockTargetDirection != DockTargetDirection::None)
    {
        vec2 targetQuadPosMin, targetQuadPosMax;
        if (currentDockTargetDirection == DockTargetDirection::Left)
        {
            targetQuadPosMin = allocatedGeometry.position;
            targetQuadPosMax = allocatedGeometry.position + vec2(allocatedGeometry.size.x * 0.5f, allocatedGeometry.size.y);
        }
        else if (currentDockTargetDirection == DockTargetDirection::Bottom)
        {
            targetQuadPosMin = allocatedGeometry.position + vec2(0, allocatedGeometry.size.y * 0.5f);
            targetQuadPosMax = allocatedGeometry.position + allocatedGeometry.size;
        }
        else if (currentDockTargetDirection == DockTargetDirection::Right)
        {
            targetQuadPosMin = allocatedGeometry.position + vec2(allocatedGeometry.size.x * 0.5f, 0);
            targetQuadPosMax = allocatedGeometry.position + allocatedGeometry.size;
        }
        else
        {
            targetQuadPosMin = allocatedGeometry.position;
            targetQuadPosMax = allocatedGeometry.position + vec2(allocatedGeometry.size.x, allocatedGeometry.size.y * 0.5f);
        }
        vec4 previewColor(1.0f, 1.0f, 1.0f, 0.3f);
        if (Ref<Theme> theme = ResolveTheme())
        {
            if (const EditorDockingStyle *style = theme->FindStyle<EditorDockingStyle>(EditorStyleNames::Docking))
                previewColor = style->previewColor;
        }
        drawElementList.AddQuad(maxLayerId, targetQuadPosMin, targetQuadPosMax, previewColor);
    }

    return maxLayerId + 1;
}

void DockTabStack::ShowTabContent(Ref<Widget> tabContent)
{
    panel->GetChild(tabContentSlotIndex)
    [
        tabContent
    ];
}

void DockTabStack::OpenTab(const Ref<DockTab> &tab)
{
    dockTabBar->AddTab(tab);
}

void DockTabStack::OnLastTabRemoved()
{
    GetDockSpace()->CleanUp();
}

Reply DockTabStack::OnDragOver(WidgetGeometry widgetGeometry, DragDropEvent &event)
{
    auto dragDropOperation = event.GetOperation();
    if (dragDropOperation.Is<DockDragDropOperation>())
    {
        currentDockTargetDirection = ComputeDockTargetDirection(widgetGeometry, event.GetPosition());

        return Reply::Handled();
    }

    return Reply::Unhandled();
}

Reply DockTabStack::OnDragLeave(WidgetGeometry widgetGeometry, DragDropEvent &event)
{
    auto dragDropOperation = event.GetOperation();
    if (dragDropOperation.Is<DockDragDropOperation>())
    {
        currentDockTargetDirection = DockTargetDirection::None;
        return Reply::Handled();
    }
    return Reply::Unhandled();
}

Reply DockTabStack::OnDrop(WidgetGeometry widgetGeometry, DragDropEvent &event)
{
    auto dragDropOperation = event.GetOperation();
    if (dragDropOperation.Is<DockDragDropOperation>())
    {
        auto dockDragDropOperation = dragDropOperation.As<DockDragDropOperation>();

        currentDockTargetDirection = ComputeDockTargetDirection(widgetGeometry, event.GetPosition());
        if (currentDockTargetDirection == DockTargetDirection::None)
        {
            return Reply::Unhandled();
        }

        // 先脱离临时浮动面板，再把标签交给目标面板。
        dockDragDropOperation->PinTab();

        auto newTabStack = CreateWidget<DockTabStack>();

        parent->PlaceNode(newTabStack, currentDockTargetDirection, this);

        newTabStack->OpenTab(dockDragDropOperation->GetDraggedTab());

        currentDockTargetDirection = DockTargetDirection::None;

        return Reply::Handled();
    }

    return Reply::Unhandled();
}

DockTabStack::DockTargetDirection DockTabStack::ComputeDockTargetDirection(WidgetGeometry widgetGeometry, vec2 position)
{
    // 使用实际布局后的标题栏高度，不能用忽略了主题最小高度和边框的期望尺寸。
    const WidgetGeometry tabBar = dockTabBar->GetPaintGeometry();
    const float contentTop = std::max(widgetGeometry.position.y, tabBar.position.y + tabBar.size.y);
    WidgetGeometry contentGeometry{
        .size = vec2(widgetGeometry.size.x, widgetGeometry.position.y + widgetGeometry.size.y - contentTop),
        .position = vec2(widgetGeometry.position.x, contentTop),
    };
    if (contentGeometry.size.x <= 0.0f || contentGeometry.size.y <= 0.0f || !contentGeometry.Contain(position))
        return DockTargetDirection::None;

    const vec2 uv = (position - contentGeometry.position) / contentGeometry.size;
    const float horizontalEdge = std::min(uv.x, 1.0f - uv.x);
    const float verticalEdge = std::min(uv.y, 1.0f - uv.y);
    if (std::min(horizontalEdge, verticalEdge) > 0.3f)
        return DockTargetDirection::None;
    if (horizontalEdge < verticalEdge)
        return uv.x < 0.5f ? DockTargetDirection::Left : DockTargetDirection::Right;
    return uv.y < 0.5f ? DockTargetDirection::Top : DockTargetDirection::Bottom;
}

}
