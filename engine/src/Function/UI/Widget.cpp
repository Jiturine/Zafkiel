#include "Function/UI/Widget.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/UISystem.h"
#include "Function/UI/Theme.h"
#include "Function/UI/Window.h"

namespace Zafkiel
{

uint32 Widget::Draw(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, Ref<Widget> parent, uint32 layerId)
{
    if (currentPaintWindow)
        currentPaintWindow->RegisterPaintedWidget(this);

    persistentState.paintParent = parent;
    persistentState.allocatedGeometry = allocatedGeometry;

    resolvedTheme = theme;
    if (!resolvedTheme && parent)
        resolvedTheme = parent->resolvedTheme;

    Theme *previousPaintTheme = currentPaintTheme;
    currentPaintTheme = resolvedTheme.get();

    bool createsClip = clipping == WidgetClipping::ClipToBounds;
    if (clipping == WidgetClipping::OnDemand)
    {
        const vec2 desiredSize = GetDesiredSize();
        createsClip = desiredSize.x > allocatedGeometry.size.x || desiredSize.y > allocatedGeometry.size.y;
    }

    if (createsClip)
        drawElementList.PushClip(ClipRect::FromGeometry(allocatedGeometry.position, allocatedGeometry.size));

    uint32 maxLayerId = layerId;
    if (!drawElementList.GetCurrentClipState().rect.IsEmpty())
        maxLayerId = GenerateDrawElements(allocatedGeometry, drawElementList, widgetGeometryList, layerId);

    if (createsClip)
        drawElementList.PopClip();

    currentPaintTheme = previousPaintTheme;

    return maxLayerId;
}

Ref<Theme> Widget::ResolveTheme() const
{
    if (theme)
        return theme;
    if (currentPaintTheme)
        return currentPaintTheme;
    return resolvedTheme;
}

bool Widget::HasMouseCapture()
{
    return UISystem::IsInitialized() && UISystem::Instance().WidgetHasMouseCapture(this);
}

bool Widget::HasKeyboardFocus()
{
    return UISystem::IsInitialized() && UISystem::Instance().WidgetHasKeyboardFocus(this);
}

WidgetPath WeakWidgetPath::ToWidgetPath() const
{
    WidgetPath widgetPath;
    for (auto &widget : std::views::reverse(widgets))
    {
        if (widget.IsValid())
        {
            widgetPath.Insert(ArrangedWidget {widget.Lock(), widget->GetPaintGeometry()}, 0);
        }
        else break;
    }
    return widgetPath;
}
    
}
