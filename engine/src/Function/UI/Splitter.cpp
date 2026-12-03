#include "Function/UI/Splitter.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/WidgetGeometryList.h"

namespace Zafkiel
{

const SplitterStyle &Splitter::GetResolvedStyle() const
{
    if (hasStyleOverride)
        return styleOverride;
    if (Ref<Theme> theme = ResolveTheme())
        if (const auto *style = theme->FindStyle<SplitterStyle>(styleName))
            return *style;
    static const SplitterStyle defaultStyle;
    return defaultStyle;
}

vec2 Splitter::GetDesiredSize() const
{
    vec2 desiredSize(0.0f, 0.0f);

    for (auto [i, child] : std::views::enumerate(children))
    {
        auto childSize = child.widget->GetDesiredSize();
        if (layoutRule == LayoutRule::Vertical)
        {
            desiredSize.y += childSize.y;
            desiredSize.x = std::max(desiredSize.x, childSize.x);
        }
        else 
        {
            desiredSize.x += childSize.x;
            desiredSize.y = std::max(desiredSize.y, childSize.y);
        }
    }

    if (!children.empty())
    {
        const float handles = static_cast<float>(children.size() - 1) * std::max(0.0f, GetResolvedStyle().handleSize);
        if (layoutRule == LayoutRule::Horizontal) desiredSize.x += handles;
        else desiredSize.y += handles;
    }
    return desiredSize;
}

void Splitter::ArrangeChildren(WidgetGeometry allocatedGeometry, std::vector<ArrangedWidget> &arrangedChildren) const 
{
    arrangedChildren.clear();
    if (children.empty())
        return;

    float totalFactor = 0.0f;

    for (auto &child : children)
    {
        totalFactor += std::max(0.0f, child.sizeFactor);
    }

    bool useEqualFactors = totalFactor <= 0.0f;
    if (useEqualFactors)
        totalFactor = static_cast<float>(children.size());

    float offset = 0;
    float alongAxisTotalSize = (layoutRule == LayoutRule::Horizontal) ? allocatedGeometry.size.x : allocatedGeometry.size.y;
    const float splitterHandleSize = std::max(0.0f, GetResolvedStyle().handleSize);
    float totalHandleSize = static_cast<float>(children.size() - 1) * splitterHandleSize;
    float resizableSize = std::max(0.0f, alongAxisTotalSize - totalHandleSize);

    for (auto &child : children)
    {
        float childFactor = useEqualFactors ? 1.0f : std::max(0.0f, child.sizeFactor);
        float alongAxisSize = childFactor / totalFactor * resizableSize;

        vec2 arrangedSize = (layoutRule == LayoutRule::Horizontal) ? vec2(alongAxisSize, allocatedGeometry.size.y)
                                                                   : vec2(allocatedGeometry.size.x, alongAxisSize);

        vec2 arrangedPosition = (layoutRule == LayoutRule::Horizontal) ? vec2(allocatedGeometry.position.x + offset, allocatedGeometry.position.y)
                                                                       : vec2(allocatedGeometry.position.x, allocatedGeometry.position.y + offset);

        arrangedChildren.emplace_back(child.widget.get(), WidgetGeometry{arrangedSize, arrangedPosition});

        offset += alongAxisSize + splitterHandleSize;
    }
}

uint32 Splitter::GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) 
{
    widgetGeometryList.AddWidgetGeometry(this, allocatedGeometry, drawElementList.GetCurrentClipState().rect, layerId);
    std::vector<ArrangedWidget> arrangedChildren;
    ArrangeChildren(allocatedGeometry, arrangedChildren);
    
    uint32 maxLayerId = layerId;
    for (auto &child : arrangedChildren)
    {
        maxLayerId = std::max(maxLayerId, child.widget->Draw(child.widgetGeometry, drawElementList, widgetGeometryList, this, layerId));
    }

    // 绘制 splitter 线
    uint32 splitterLayerId = maxLayerId + 1;

    const SplitterStyle &style = GetResolvedStyle();
    const float splitterHandleSize = std::max(0.0f, style.handleSize);
    for (uint32 splitterIndex = 1; splitterIndex < arrangedChildren.size(); splitterIndex++)
    {
        auto &arrangedChild = arrangedChildren[splitterIndex];
        vec2 handlePosition = arrangedChild.widgetGeometry.position - ((layoutRule == LayoutRule::Horizontal) ? 
                              vec2(splitterHandleSize, 0) : vec2(0, splitterHandleSize));
        vec2 handleSize = (layoutRule == LayoutRule::Horizontal) ? vec2(splitterHandleSize, arrangedChild.widgetGeometry.size.y)
                                                                 : vec2(arrangedChild.widgetGeometry.size.x, splitterHandleSize);
        const bool hovered = hoveredHandleIndex == static_cast<int32>(splitterIndex - 1);
        const Brush &brush = hovered ? (isResizing ? style.resizing : style.hovered) : style.normal;
        brush.Draw(drawElementList, splitterLayerId, {handleSize, handlePosition});
    }
    return splitterLayerId;
}

CursorReply Splitter::OnCursorQuery(WidgetGeometry widgetGeometry, PointerEvent &event) 
{
    if (isResizing)
    {
        if (layoutRule == LayoutRule::Horizontal)
            return CursorReply::Cursor(CursorType::ResizeLeftRight);
        else
            return CursorReply::Cursor(CursorType::ResizeUpDown);
    }

    std::vector<ArrangedWidget> arrangedChildren;
    ArrangeChildren(widgetGeometry, arrangedChildren);

    hoveredHandleIndex = GetHandleIndexUnderMouse(event.GetPosition(), arrangedChildren);
    if (hoveredHandleIndex != INDEX_NONE)
    {
        if (layoutRule == LayoutRule::Horizontal)
            return CursorReply::Cursor(CursorType::ResizeLeftRight);
        else
            return CursorReply::Cursor(CursorType::ResizeUpDown);
    }
    return CursorReply::Unhandled();
}

int32 Splitter::GetHandleIndexUnderMouse(vec2 mousePosition, const std::vector<ArrangedWidget> &arrangedChildren)
{
    const SplitterStyle &style = GetResolvedStyle();
    const float splitterHandleSize = std::max(0.0f, style.handleSize);
    const float hitDetectionHandleSize = std::max(splitterHandleSize, style.hitDetectionSize);
    for (int childIndex = 1; childIndex < arrangedChildren.size(); childIndex++)
    {
        const auto &geometry = arrangedChildren[childIndex].widgetGeometry;
        if (layoutRule == LayoutRule::Horizontal)
        {
            float handleCenter = arrangedChildren[childIndex].widgetGeometry.position.x - 0.5f * splitterHandleSize;
            float leftBound = handleCenter - 0.5f * hitDetectionHandleSize;
            float rightBound = handleCenter + 0.5f * hitDetectionHandleSize;

            if (mousePosition.x > leftBound && mousePosition.x < rightBound &&
                mousePosition.y >= geometry.position.y && mousePosition.y <= geometry.position.y + geometry.size.y)
                return childIndex - 1;
        }
        else
        {
            float handleCenter = arrangedChildren[childIndex].widgetGeometry.position.y - 0.5f * splitterHandleSize;
            float topBound = handleCenter - 0.5f * hitDetectionHandleSize;
            float bottomBound = handleCenter + 0.5f * hitDetectionHandleSize;

            if (mousePosition.y > topBound && mousePosition.y < bottomBound &&
                mousePosition.x >= geometry.position.x && mousePosition.x <= geometry.position.x + geometry.size.x)
                return childIndex - 1;
        }
    }
    return INDEX_NONE;
}

Reply Splitter::OnMouseButtonDown(WidgetGeometry widgetGeometry, PointerEvent &event)
{
    if (event.GetEffectingButton() == MouseButton::Left)
    {
        std::vector<ArrangedWidget> arrangedChildren;
        ArrangeChildren(widgetGeometry, arrangedChildren);
        hoveredHandleIndex = GetHandleIndexUnderMouse(event.GetPosition(), arrangedChildren);
        if (hoveredHandleIndex != INDEX_NONE)
        {
            isResizing = true;
            return Reply::Handled().CaptureMouse(this);
        }
    }
    return Reply::Unhandled();
}

Reply Splitter::OnMouseMove(WidgetGeometry widgetGeometry, PointerEvent& event) 
{
    if (isResizing && HasMouseCapture())
    {
        HandleResizing(widgetGeometry, event.GetPosition());
    }
    else
    {
        std::vector<ArrangedWidget> arrangedChildren;
        ArrangeChildren(widgetGeometry, arrangedChildren);
        hoveredHandleIndex = GetHandleIndexUnderMouse(event.GetPosition(), arrangedChildren);
    }
    return Reply::Unhandled();
}

Reply Splitter::OnMouseLeave(WidgetGeometry, PointerEvent &)
{
    if (!isResizing)
        hoveredHandleIndex = INDEX_NONE;
    return Reply::Unhandled();
}

Reply Splitter::OnMouseButtonUp(WidgetGeometry widgetGeometry, PointerEvent &event) 
{
    if (event.GetEffectingButton() == MouseButton::Left && isResizing)
    {
        isResizing = false;
        return Reply::Handled().ReleaseMouseCapture();
    }
    return Reply::Unhandled();
}

void Splitter::HandleResizing(WidgetGeometry widgetGeometry, vec2 mousePosition)
{
    std::vector<ArrangedWidget> arrangedChildren;
    ArrangeChildren(widgetGeometry, arrangedChildren);

    if (hoveredHandleIndex < 0 || static_cast<size_t>(hoveredHandleIndex + 1) >= arrangedChildren.size())
        return;

    float mousePosAlongAxis = GetAlongAxis(mousePosition);
    const float splitterHandleSize = std::max(0.0f, GetResolvedStyle().handleSize);
    float handleCenterPosAlongAxis = GetAlongAxis(arrangedChildren[hoveredHandleIndex + 1].widgetGeometry.position) - 0.5f * splitterHandleSize;
    float delta = mousePosAlongAxis - handleCenterPosAlongAxis;

    int beforeHandleIndex = hoveredHandleIndex;
    int afterHandleIndex = hoveredHandleIndex + 1;

    float slotBeforeOldSize = GetAlongAxis(arrangedChildren[beforeHandleIndex].widgetGeometry.size);
    float slotAfterOldSize = GetAlongAxis(arrangedChildren[afterHandleIndex].widgetGeometry.size);

    float slotBeforeNewSize = slotBeforeOldSize + delta;
    float slotAfterNewSize = slotAfterOldSize - delta;

    if (slotBeforeNewSize < 0.0f || slotAfterNewSize < 0.0f)
        return;

    float totalSize = slotBeforeNewSize + slotAfterNewSize;
    float totalSizeFactor = children[beforeHandleIndex].sizeFactor + children[afterHandleIndex].sizeFactor;

    children[beforeHandleIndex].sizeFactor = totalSizeFactor * (slotBeforeNewSize / totalSize);
    children[afterHandleIndex].sizeFactor = totalSizeFactor * (slotAfterNewSize / totalSize);
}

}
