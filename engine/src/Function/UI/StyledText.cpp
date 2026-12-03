#include "Function/UI/StyledText.h"

#include "Function/UI/DrawElementList.h"

namespace Zafkiel
{

namespace
{
const TextStyle DefaultTextStyle;
}

void StyledText::Construct(std::string text, std::string styleName, Ref<Theme> theme)
{
    textLayout.SetText(MoveTemp(text));
    this->styleName = MoveTemp(styleName);
    SetTheme(MoveTemp(theme));
}

void StyledText::SetText(std::string text)
{
    textLayout.SetText(MoveTemp(text));
}

uint32 StyledText::GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElementList,
                                        WidgetGeometryList &, uint32 layerId)
{
    const TextStyle &style = ResolveStyleOrDefault();
    ApplyStyle(style, geometry.size.x);
    if (style.font)
        style.font->EnsureGlyphs(textLayout.GetText());

    float yOffset = 0.0f;
    for (const TextLayoutLine &line : textLayout.GetLines())
    {
        const std::string lineText = textLayout.GetText().substr(
            line.range.beginByte, line.range.endByte - line.range.beginByte);
        drawElementList.AddText(layerId, lineText, style.font.get(), style.fontSize,
                                geometry.position + vec2(0.0f, yOffset), style.color);
        yOffset += style.fontSize * 1.5f;
    }
    return layerId;
}

vec2 StyledText::GetDesiredSize() const
{
    const TextStyle &style = ResolveStyleOrDefault();
    ApplyStyle(style, style.wrapWidth);
    if (style.font)
        style.font->EnsureGlyphs(textLayout.GetText());
    return textLayout.GetDesiredSize();
}

StyledText *StyledText::SetStyleName(std::string name)
{
    styleName = MoveTemp(name);
    return this;
}

StyledText *StyledText::SetStyle(TextStyle style)
{
    styleOverride = MoveTemp(style);
    hasStyleOverride = true;
    return this;
}

StyledText *StyledText::ClearStyleOverride()
{
    hasStyleOverride = false;
    return this;
}

const TextStyle *StyledText::GetResolvedStyle() const
{
    if (hasStyleOverride)
        return &styleOverride;
    Ref<Theme> resolvedTheme = ResolveTheme();
    return resolvedTheme ? resolvedTheme->FindStyle<TextStyle>(styleName) : nullptr;
}

const TextStyle &StyledText::ResolveStyleOrDefault() const
{
    const TextStyle *style = GetResolvedStyle();
    return style ? *style : DefaultTextStyle;
}

void StyledText::ApplyStyle(const TextStyle &style, float availableWidth) const
{
    textLayout.SetFont(style.font);
    textLayout.SetFontSize(std::max(0.0f, style.fontSize));
    textLayout.SetWrap(style.wrap);
    textLayout.SetWrapWidth(style.wrap ? std::min(style.wrapWidth, availableWidth) : style.wrapWidth);
}

}
