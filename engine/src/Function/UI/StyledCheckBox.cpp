#include "Function/UI/StyledCheckBox.h"

#include "Function/UI/DrawElementList.h"
#include "Function/UI/LayoutUtils.h"

namespace Zafkiel
{

namespace
{
const CheckBoxStyle EmptyCheckBoxStyle;
}

void StyledCheckBox::Construct(CheckBoxState initialState, Ref<Theme> theme, std::string styleName)
{
    CheckBox::Construct(initialState, ButtonClickMethod::DownAndUp);
    SetTheme(MoveTemp(theme));
    this->styleName = MoveTemp(styleName);
}

uint32 StyledCheckBox::GenerateDrawElements(WidgetGeometry allocatedGeometry,
                                            DrawElementList &drawElementList,
                                            WidgetGeometryList &widgetGeometryList,
                                            uint32 layerId)
{
    GetCurrentIndicatorBrush().Draw(drawElementList, layerId, GetIndicatorGeometry(allocatedGeometry));
    return Button::GenerateDrawElements(allocatedGeometry, drawElementList, widgetGeometryList, layerId);
}

void StyledCheckBox::ArrangeChildren(WidgetGeometry allocatedGeometry,
                                     std::vector<ArrangedWidget> &arrangedChildren) const
{
    arrangedChildren.clear();
    if (!content.IsValid())
        return;

    const CheckBoxStyle *style = GetResolvedStyle();
    const Padding padding = style ? style->contentPadding : Padding{};
    const vec2 indicatorSize = style ? style->indicatorSize : vec2(0.0f);
    const float spacing = style ? style->indicatorContentSpacing : 0.0f;

    WidgetGeometry contentArea;
    contentArea.position = allocatedGeometry.position
        + vec2(padding.left + indicatorSize.x + spacing, padding.top);
    const vec2 remainingSize = allocatedGeometry.size
        - vec2(padding.left + padding.right + indicatorSize.x + spacing,
               padding.top + padding.bottom);
    contentArea.size = vec2(std::max(0.0f, remainingSize.x),
                            std::max(0.0f, remainingSize.y));
    arrangedChildren.push_back(LayoutUtils::ArrangeSingleChild(content, contentArea));
}

vec2 StyledCheckBox::GetDesiredSize() const
{
    const CheckBoxStyle *style = GetResolvedStyle();
    const Padding padding = style ? style->contentPadding : Padding{};
    const vec2 indicatorSize = style ? style->indicatorSize : vec2(0.0f);
    const float spacing = content.IsValid() && style ? style->indicatorContentSpacing : 0.0f;
    const vec2 contentSize = content.IsValid() ? content.widget->GetDesiredSize() : vec2(0.0f);

    vec2 desiredSize(
        padding.left + indicatorSize.x + spacing + contentSize.x + padding.right,
        padding.top + std::max(indicatorSize.y, contentSize.y) + padding.bottom);
    if (style)
        desiredSize = vec2(std::max(desiredSize.x, style->minimumSize.x),
                           std::max(desiredSize.y, style->minimumSize.y));
    return desiredSize;
}

Reply StyledCheckBox::OnMouseEnter(WidgetGeometry geometry, PointerEvent &event)
{
    isHovered = true;
    return CheckBox::OnMouseEnter(geometry, event);
}

Reply StyledCheckBox::OnMouseLeave(WidgetGeometry geometry, PointerEvent &event)
{
    isHovered = false;
    return CheckBox::OnMouseLeave(geometry, event);
}

StyledCheckBox *StyledCheckBox::SetTheme(Ref<Theme> inTheme)
{
    Widget::SetTheme(MoveTemp(inTheme));
    return this;
}

StyledCheckBox *StyledCheckBox::SetStyleName(std::string inStyleName)
{
    styleName = MoveTemp(inStyleName);
    return this;
}

StyledCheckBox *StyledCheckBox::SetStyle(CheckBoxStyle inStyle)
{
    styleOverride = MoveTemp(inStyle);
    hasStyleOverride = true;
    return this;
}

StyledCheckBox *StyledCheckBox::ClearStyleOverride()
{
    hasStyleOverride = false;
    return this;
}

const CheckBoxStyle *StyledCheckBox::GetResolvedStyle() const
{
    if (hasStyleOverride)
        return &styleOverride;
    Ref<Theme> resolvedTheme = ResolveTheme();
    return resolvedTheme ? resolvedTheme->FindStyle<CheckBoxStyle>(styleName) : nullptr;
}

const Brush &StyledCheckBox::GetCurrentIndicatorBrush() const
{
    const CheckBoxStyle *style = GetResolvedStyle();
    if (!style)
        return EmptyCheckBoxStyle.unchecked.normal;

    const CheckBoxStateStyle *stateStyle = &style->unchecked;
    if (GetCheckState() == CheckBoxState::Checked)
        stateStyle = &style->checked;
    else if (GetCheckState() == CheckBoxState::Undetermined)
        stateStyle = &style->undetermined;

    if (!IsEnabled())
        return stateStyle->disabled;
    if (IsPressed())
        return stateStyle->pressed;
    if (isHovered)
        return stateStyle->hovered;
    return stateStyle->normal;
}

WidgetGeometry StyledCheckBox::GetIndicatorGeometry(WidgetGeometry allocatedGeometry) const
{
    const CheckBoxStyle *style = GetResolvedStyle();
    if (!style)
        return {.position = allocatedGeometry.position};

    const float availableHeight = std::max(
        0.0f, allocatedGeometry.size.y - style->contentPadding.top - style->contentPadding.bottom);
    const vec2 size(
        std::max(0.0f, std::min(style->indicatorSize.x, allocatedGeometry.size.x)),
        std::max(0.0f, std::min(style->indicatorSize.y, availableHeight)));
    return {
        .size = size,
        .position = allocatedGeometry.position
            + vec2(style->contentPadding.left,
                   style->contentPadding.top + (availableHeight - size.y) * 0.5f),
    };
}

}
