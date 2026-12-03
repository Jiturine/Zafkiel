#include "Function/UI/ScrollView.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/WidgetGeometryList.h"

namespace Zafkiel
{

namespace
{

WidgetGeometry GetViewportGeometry(const SingleWidgetSlot &content, WidgetGeometry allocatedGeometry)
{
    const vec2 paddingSize(
        content.padding.left + content.padding.right,
        content.padding.top + content.padding.bottom);

    return {
        .size = glm::max(allocatedGeometry.size - paddingSize, vec2(0.0f)),
        .position = allocatedGeometry.position + vec2(content.padding.left, content.padding.top),
    };
}

}

void ScrollView::Construct()
{
    clipping = WidgetClipping::ClipToBounds;
}

uint32 ScrollView::GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList,
                                        WidgetGeometryList &widgetGeometryList, uint32 layerId)
{
    widgetGeometryList.AddWidgetGeometry(this, allocatedGeometry, drawElementList.GetCurrentClipState().rect, layerId);
    return CompoundWidget::GenerateDrawElements(allocatedGeometry, drawElementList, widgetGeometryList, layerId);
}

void ScrollView::ArrangeChildren(WidgetGeometry allocatedGeometry,
                                 std::vector<ArrangedWidget> &arrangedChildren) const
{
    arrangedChildren.clear();
    if (!content.IsValid())
        return;

    const WidgetGeometry viewport = GetViewportGeometry(content, allocatedGeometry);
    const vec2 desiredSize = content.widget->GetDesiredSize();
    const float effectiveOffset = GetEffectiveScrollOffset(allocatedGeometry);

    arrangedChildren.push_back({
        .widget = content.widget,
        .widgetGeometry = {
            .size = vec2(viewport.size.x, std::max(viewport.size.y, desiredSize.y)),
            .position = viewport.position - vec2(0.0f, effectiveOffset),
        },
    });
}

Reply ScrollView::OnMouseWheel(WidgetGeometry widgetGeometry, PointerEvent &event)
{
    const float maximumOffset = GetMaximumScrollOffset(widgetGeometry);
    const float oldOffset = std::clamp(scrollOffset, 0.0f, maximumOffset);
    const float newOffset = std::clamp(
        oldOffset - event.GetDeltaWheel().y * wheelScrollAmount,
        0.0f,
        maximumOffset);

    scrollOffset = newOffset;
    return newOffset != oldOffset ? Reply::Handled() : Reply::Unhandled();
}

vec2 ScrollView::GetDesiredSize() const
{
    if (!content.IsValid())
        return vec2(0.0f);

    const vec2 paddingSize(
        content.padding.left + content.padding.right,
        content.padding.top + content.padding.bottom);
    return content.widget->GetDesiredSize() + paddingSize;
}

float ScrollView::GetMaximumScrollOffset(WidgetGeometry allocatedGeometry) const
{
    if (!content.IsValid())
        return 0.0f;

    const WidgetGeometry viewport = GetViewportGeometry(content, allocatedGeometry);
    return std::max(0.0f, content.widget->GetDesiredSize().y - viewport.size.y);
}

float ScrollView::GetEffectiveScrollOffset(WidgetGeometry allocatedGeometry) const
{
    scrollOffset = std::clamp(scrollOffset, 0.0f, GetMaximumScrollOffset(allocatedGeometry));
    return scrollOffset;
}

}
