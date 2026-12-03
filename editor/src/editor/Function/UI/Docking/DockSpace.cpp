#include "editor/Function/UI/Docking/DockSpace.h"
#include "editor/Function/UI/Docking/DockDragDropOperation.h"
#include "editor/Function/UI/Docking/DockTabStack.h"
#include "editor/Function/UI/EditorTheme.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/WidgetGeometryList.h"

namespace Zafkiel
{

uint32 DockSpace::GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) 
{
    widgetGeometryList.AddWidgetGeometry(this, allocatedGeometry, drawElementList.GetCurrentClipState().rect, layerId);
    
    uint32 maxLayerId = DockSplitter::GenerateDrawElements(allocatedGeometry, drawElementList, widgetGeometryList, layerId);

    if (children.empty() && currentDockTargetDirection != DockTargetDirection::None)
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
    maxLayerId++;

    for (auto &subWindow : subWindows)
    {
        maxLayerId = std::max(maxLayerId, subWindow->Draw(subWindow->GetWindowGeometry(), drawElementList, widgetGeometryList, persistentState.paintParent.Lock(), maxLayerId + 1));
    }

    return maxLayerId;
}

DockSpace::DockTargetDirection DockSpace::ComputeDockTargetDirection(WidgetGeometry widgetGeometry, vec2 position)
{
    vec2 contentCenter = widgetGeometry.Center();

    vec2 lt = widgetGeometry.position;
    vec2 rt = widgetGeometry.position + vec2(widgetGeometry.size.x, 0);
    vec2 lb = widgetGeometry.position + vec2(0, widgetGeometry.size.y);
    vec2 rb = widgetGeometry.position + widgetGeometry.size;

    vec2 clt = lt - contentCenter;
    vec2 crt = rt - contentCenter;
    vec2 clb = lb - contentCenter;
    vec2 crb = rb - contentCenter;
    vec2 cpos = position - contentCenter;

    if (vec2::cross(clt, cpos) > 0 && vec2::cross(cpos, crt) > 0 &&
        position.y - widgetGeometry.position.y > 0 && position.y - widgetGeometry.position.y < widgetGeometry.size.y * 0.3f)
    {
        return DockTargetDirection::Top;
    }
    if (vec2::cross(clb, cpos) > 0 && vec2::cross(cpos, clt) > 0 &&
        position.x - widgetGeometry.position.x > 0 && position.x - widgetGeometry.position.x < widgetGeometry.size.x * 0.3f)
    {
        return DockTargetDirection::Left;
    }
    if (vec2::cross(crb, cpos) > 0 && vec2::cross(cpos, clb) > 0 &&
        position.y - widgetGeometry.position.y > widgetGeometry.size.y * 0.7f && position.y - widgetGeometry.position.y < widgetGeometry.size.y)
    {
        return DockTargetDirection::Bottom;
    }
    if (vec2::cross(crt, cpos) > 0 && vec2::cross(cpos, crb) > 0 &&
        position.x - widgetGeometry.position.x > widgetGeometry.size.x * 0.7f && position.x - widgetGeometry.position.x < widgetGeometry.size.x)
    {
        return DockTargetDirection::Right;
    }
    return DockTargetDirection::None;
}

Reply DockSpace::OnDragOver(WidgetGeometry widgetGeometry, DragDropEvent &event) 
{
    if (!children.empty())
    {
        currentDockTargetDirection = DockTargetDirection::None;
        return Reply::Unhandled();
    }

    auto dragDropOperation = event.GetOperation();
    if (dragDropOperation.Is<DockDragDropOperation>())
    {
        currentDockTargetDirection = ComputeDockTargetDirection(widgetGeometry, event.GetPosition());

        return Reply::Handled();
    }

    return Reply::Unhandled();
}

Reply DockSpace::OnDragLeave(WidgetGeometry widgetGeometry, DragDropEvent &event)
{
    auto dragDropOperation = event.GetOperation();
    if (dragDropOperation.Is<DockDragDropOperation>())
    {
        currentDockTargetDirection = DockTargetDirection::None;
        return Reply::Handled();
    }
    return Reply::Unhandled();
}

Reply DockSpace::OnDrop(WidgetGeometry widgetGeometry, DragDropEvent &event)
{
    if (!children.empty())
    {
        currentDockTargetDirection = DockTargetDirection::None;
        return Reply::Unhandled();
    }

    auto dragDropOperation = event.GetOperation();
    if (dragDropOperation.Is<DockDragDropOperation>())
    {
        auto dockDragDropOperation = dragDropOperation.As<DockDragDropOperation>();

        if (currentDockTargetDirection == DockTargetDirection::None)
        {
            return Reply::Unhandled();
        }

        // 先脱离临时浮动面板，避免拖拽结束时清掉刚建立的新父节点。
        dockDragDropOperation->PinTab();

        auto newTabStack = CreateWidget<DockTabStack>();
        
        newTabStack->OpenTab(dockDragDropOperation->GetDraggedTab());

        if (currentDockTargetDirection == DockTargetDirection::Left || currentDockTargetDirection == DockTargetDirection::Top)
        {
            InsertChild(newTabStack, 0);
        }
        else
        {
            AddChild(newTabStack);
        }

        currentDockTargetDirection = DockTargetDirection::None;

        return Reply::Handled();
    }

    return Reply::Unhandled();
}

void DockSpace::CleanUp()
{
    auto cleanUpResult = CleanUpNodes();

    if (cleanUpResult == CleanUpResult::NoTabsUnderNode)
    {
        if (parentSubWindow.IsValid())
        {
            auto subWindow = parentSubWindow.Lock();
            subWindow->GetParentDockSpace()->RemoveSubWindow(subWindow);
        }
    }
}

}
