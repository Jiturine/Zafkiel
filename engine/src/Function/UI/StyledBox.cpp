#include "Function/UI/StyledBox.h"

#include "Function/UI/DrawElementList.h"
#include "Function/UI/LayoutUtils.h"

namespace Zafkiel
{

void StyledBox::Construct(std::string styleName, Ref<Theme> theme)
{
    this->styleName = MoveTemp(styleName);
    SetTheme(MoveTemp(theme));
}

uint32 StyledBox::GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElementList,
                                       WidgetGeometryList &widgetGeometryList, uint32 layerId)
{
    const BoxStyle *style = GetResolvedStyle();
    if (style)
    {
        style->background.Draw(drawElementList, layerId, geometry);
        const float width = std::max(0.0f, std::min({style->borderWidth, geometry.size.x * 0.5f, geometry.size.y * 0.5f}));
        if (width > 0.0f && style->border.IsDrawable())
        {
            // 四条边单独绘制，内部透明时也不会被边框填满。
            style->border.Draw(drawElementList, layerId, {vec2(geometry.size.x, width), geometry.position});
            style->border.Draw(drawElementList, layerId, {
                vec2(geometry.size.x, width), geometry.position + vec2(0.0f, geometry.size.y - width)});
            style->border.Draw(drawElementList, layerId, {
                vec2(width, geometry.size.y - width * 2.0f), geometry.position + vec2(0.0f, width)});
            style->border.Draw(drawElementList, layerId, {
                vec2(width, geometry.size.y - width * 2.0f), geometry.position + vec2(geometry.size.x - width, width)});
        }
    }
    const uint32 contentLayer = style && (style->background.IsDrawable() || style->border.IsDrawable())
        ? layerId + 1 : layerId;
    return CompoundWidget::GenerateDrawElements(geometry, drawElementList, widgetGeometryList, contentLayer);
}

void StyledBox::ArrangeChildren(WidgetGeometry geometry, std::vector<ArrangedWidget> &arrangedChildren) const
{
    if (!content.IsValid())
        return;
    SingleWidgetSlot styledContent = content;
    if (GetResolvedStyle())
        styledContent.padding = GetContentPadding();
    arrangedChildren.push_back(LayoutUtils::ArrangeSingleChild(styledContent, geometry));
}

vec2 StyledBox::GetDesiredSize() const
{
    const BoxStyle *style = GetResolvedStyle();
    const Padding padding = GetContentPadding();
    vec2 desired = content.IsValid() ? content.widget->GetDesiredSize() : vec2(0.0f);
    desired.x += padding.left + padding.right;
    desired.y += padding.top + padding.bottom;
    if (style)
    {
        desired.x = std::max(desired.x, style->minimumSize.x);
        desired.y = std::max(desired.y, style->minimumSize.y);
    }
    return desired;
}

Padding StyledBox::GetContentPadding() const
{
    const BoxStyle *style = GetResolvedStyle();
    if (!style)
        return content.padding;
    Padding padding = style->contentPadding;
    const float width = style->border.IsDrawable() ? std::max(0.0f, style->borderWidth) : 0.0f;
    padding.top += width;
    padding.bottom += width;
    padding.left += width;
    padding.right += width;
    return padding;
}

StyledBox *StyledBox::SetStyleName(std::string name)
{
    styleName = MoveTemp(name);
    return this;
}

StyledBox *StyledBox::SetStyle(BoxStyle style)
{
    styleOverride = MoveTemp(style);
    hasStyleOverride = true;
    return this;
}

StyledBox *StyledBox::ClearStyleOverride()
{
    hasStyleOverride = false;
    return this;
}

const BoxStyle *StyledBox::GetResolvedStyle() const
{
    if (hasStyleOverride)
        return &styleOverride;
    Ref<Theme> resolvedTheme = ResolveTheme();
    return resolvedTheme ? resolvedTheme->FindStyle<BoxStyle>(styleName) : nullptr;
}

}
