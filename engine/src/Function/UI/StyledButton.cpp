#include "Function/UI/StyledButton.h"

#include "Function/UI/DrawElementList.h"
#include "Function/UI/LayoutUtils.h"

namespace Zafkiel
{

namespace
{
const ButtonStyle EmptyButtonStyle;
}

void StyledButton::Construct(ButtonClickMethod clickMethod, Ref<Theme> theme, std::string styleName)
{
    Button::Construct(clickMethod);
    SetTheme(MoveTemp(theme));
    this->styleName = MoveTemp(styleName);
}

uint32 StyledButton::GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList,
                                          WidgetGeometryList &widgetGeometryList, uint32 layerId)
{
    const Brush &brush = GetCurrentBrush();
    brush.Draw(drawElementList, layerId, allocatedGeometry);
    const uint32 contentLayer = brush.IsDrawable() ? layerId + 1 : layerId;
    return Button::GenerateDrawElements(allocatedGeometry, drawElementList, widgetGeometryList, contentLayer);
}

void StyledButton::ArrangeChildren(WidgetGeometry allocatedGeometry,
                                   std::vector<ArrangedWidget> &arrangedChildren) const
{
    if (!content.IsValid())
        return;

    SingleWidgetSlot styledContent = content;
    styledContent.padding = GetCurrentPadding();
    arrangedChildren.push_back(LayoutUtils::ArrangeSingleChild(styledContent, allocatedGeometry));
}

vec2 StyledButton::GetDesiredSize() const
{
    const ButtonStyle *style = GetResolvedStyle();
    const Padding padding = GetCurrentPadding();
    vec2 desiredSize = content.IsValid() ? content.widget->GetDesiredSize() : vec2(0.0f);
    desiredSize.x += padding.left + padding.right;
    desiredSize.y += padding.top + padding.bottom;
    if (style)
    {
        desiredSize.x = std::max(desiredSize.x, style->minimumSize.x);
        desiredSize.y = std::max(desiredSize.y, style->minimumSize.y);
    }
    return desiredSize;
}

Reply StyledButton::OnMouseEnter(WidgetGeometry geometry, PointerEvent &event)
{
    isHovered = true;
    return Button::OnMouseEnter(geometry, event);
}

Reply StyledButton::OnMouseLeave(WidgetGeometry geometry, PointerEvent &event)
{
    isHovered = false;
    return Button::OnMouseLeave(geometry, event);
}

StyledButton *StyledButton::SetTheme(Ref<Theme> inTheme)
{
    Widget::SetTheme(MoveTemp(inTheme));
    return this;
}

StyledButton *StyledButton::SetStyleName(std::string inStyleName)
{
    styleName = MoveTemp(inStyleName);
    return this;
}

StyledButton *StyledButton::SetStyle(ButtonStyle inStyle)
{
    styleOverride = MoveTemp(inStyle);
    hasStyleOverride = true;
    return this;
}

StyledButton *StyledButton::ClearStyleOverride()
{
    hasStyleOverride = false;
    return this;
}

const ButtonStyle *StyledButton::GetResolvedStyle() const
{
    if (hasStyleOverride)
        return &styleOverride;
    Ref<Theme> resolvedTheme = ResolveTheme();
    return resolvedTheme ? resolvedTheme->FindStyle<ButtonStyle>(styleName) : nullptr;
}

const Brush &StyledButton::GetCurrentBrush() const
{
    const ButtonStyle *style = GetResolvedStyle();
    if (!style)
        return EmptyButtonStyle.normal;
    if (!isEnabled)
        return style->disabled;
    if (IsPressed())
        return style->pressed;
    if (isHovered)
        return style->hovered;
    return style->normal;
}

Padding StyledButton::GetCurrentPadding() const
{
    const ButtonStyle *style = GetResolvedStyle();
    if (!style)
        return {};
    return IsPressed() ? style->pressedContentPadding : style->contentPadding;
}

}
