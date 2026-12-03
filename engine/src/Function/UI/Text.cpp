#include "Function/UI/Text.h"
#include "Function/UI/DrawElementList.h"

namespace Zafkiel
{

uint32 Text::GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId)
{
    if (font)
        font->EnsureGlyphs(textLayout.GetText());
    float effectiveWidth = glm::min(allocatedGeometry.size.x, wrapWidth);
    textLayout.SetWrapWidth(effectiveWidth);

    float yOffset = 0.0f;
    const std::string &text = textLayout.GetText();
    for (const auto &line : textLayout.GetLines())
    {
        const std::string lineText = text.substr(line.range.beginByte, line.range.endByte - line.range.beginByte);
        drawElementList.AddText(layerId, lineText, font.get(), fontSize,
                                allocatedGeometry.position + vec2(0.0f, yOffset), color);
        yOffset += fontSize * 1.5f;
    }
    return layerId;
}

vec2 Text::GetDesiredSize() const
{
    if (font)
        font->EnsureGlyphs(textLayout.GetText());
    textLayout.SetWrapWidth(wrapWidth);
    return textLayout.GetDesiredSize();
}

}
