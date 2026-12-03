#include "Function/UI/TextLayout.h"
#include "Core/Internationalization/ICU.h"
#include "unicode/utf8.h"

namespace Zafkiel
{

namespace
{

class FontTextLayoutMetrics : public ITextLayoutMetrics
{
  public:
    float Measure(std::string_view text, const Ref<Font> &font, float fontSize) const override
    {
        if (!font || text.empty())
            return 0.0f;

        float width = 0.0f;
        const char *data = text.data();
        const int32 length = static_cast<int32>(text.size());
        int32 index = 0;

        while (index < length)
        {
            UChar32 character;
            U8_NEXT(data, index, length, character);
            if (character < 0)
                break;

            const GlyphData *glyph = font->GetGlyphData(character);
            if (!glyph)
                continue;

            if (index < length)
            {
                int32 nextIndex = index;
                UChar32 nextCharacter;
                U8_NEXT(data, nextIndex, length, nextCharacter);
                width += (glyph->advance + font->GetKerning(character, nextCharacter)) * fontSize;
            }
            else
            {
                width += (glyph->planeCoordMax.x - glyph->planeCoordMin.x) * fontSize;
            }
        }
        return width;
    }

    float GetLineHeight(const Ref<Font> &, float fontSize) const override
    {
        return fontSize * 1.5f;
    }
};

}

TextLayout::TextLayout()
    : TextLayout(std::make_unique<FontTextLayoutMetrics>())
{
}

TextLayout::TextLayout(std::unique_ptr<ITextLayoutMetrics> metrics)
    : metrics(MoveTemp(metrics))
{
    assert(this->metrics);
}

void TextLayout::SetText(std::string value)
{
    if (text == value)
        return;
    text = MoveTemp(value);
    dirty = true;
}

void TextLayout::SetFont(const Ref<Font> &value)
{
    if (font == value)
        return;
    font = value;
    fontRevision = font ? font->GetRevision() : 0;
    dirty = true;
}

void TextLayout::SetFontSize(float value)
{
    value = std::max(0.0f, value);
    if (fontSize == value)
        return;
    fontSize = value;
    dirty = true;
}

void TextLayout::SetWrap(bool value)
{
    if (wrap == value)
        return;
    wrap = value;
    dirty = true;
}

void TextLayout::SetWrapWidth(float value)
{
    value = std::max(0.0f, value);
    if (wrapWidth == value)
        return;
    wrapWidth = value;
    dirty = true;
}

void TextLayout::SetWrappingPolicy(TextWrappingPolicy value)
{
    if (wrappingPolicy == value)
        return;
    wrappingPolicy = value;
    dirty = true;
}

const std::vector<TextLayoutLine> &TextLayout::GetLines() const
{
    UpdateIfDirty();
    return lines;
}

const std::vector<TextLayoutCluster> &TextLayout::GetClusters() const
{
    UpdateIfDirty();
    return clusters;
}

vec2 TextLayout::GetDesiredSize() const
{
    UpdateIfDirty();

    float maximumWidth = 0.0f;
    for (const auto &line : lines)
        maximumWidth = std::max(maximumWidth, line.width);

    return vec2(maximumWidth, lines.size() * metrics->GetLineHeight(font, fontSize));
}

float TextLayout::GetLineHeight() const
{
    return metrics->GetLineHeight(font, fontSize);
}

uint32 TextLayout::GetPreviousGrapheme(uint32 byteOffset) const
{
    UpdateIfDirty();
    byteOffset = std::min(byteOffset, static_cast<uint32>(text.size()));
    uint32 previous = 0;
    for (const auto &cluster : clusters)
    {
        if (cluster.range.endByte >= byteOffset)
            return cluster.range.beginByte;
        previous = cluster.range.endByte;
    }
    return previous;
}

uint32 TextLayout::GetNextGrapheme(uint32 byteOffset) const
{
    UpdateIfDirty();
    byteOffset = std::min(byteOffset, static_cast<uint32>(text.size()));
    for (const auto &cluster : clusters)
    {
        if (cluster.range.endByte > byteOffset)
            return cluster.range.endByte;
    }
    return static_cast<uint32>(text.size());
}

uint32 TextLayout::HitTest(vec2 position) const
{
    UpdateIfDirty();
    if (lines.empty())
        return 0;

    const float lineHeight = GetLineHeight();
    const uint32 lineIndex = lineHeight > 0.0f
        ? std::min(static_cast<uint32>(std::max(0.0f, position.y) / lineHeight), static_cast<uint32>(lines.size() - 1))
        : 0;
    const auto &line = lines[lineIndex];
    if (position.x <= 0.0f)
        return line.range.beginByte;

    for (const auto &cluster : clusters)
    {
        if (cluster.lineIndex != lineIndex)
            continue;
        if (position.x < cluster.offset + cluster.advance * 0.5f)
            return cluster.range.beginByte;
        if (position.x < cluster.offset + cluster.advance)
            return cluster.range.endByte;
    }
    return line.range.endByte;
}

vec2 TextLayout::GetCaretPosition(uint32 byteOffset) const
{
    UpdateIfDirty();
    byteOffset = ClampToGraphemeBoundary(byteOffset);
    const float lineHeight = GetLineHeight();

    for (uint32 lineIndex = 0; lineIndex < lines.size(); ++lineIndex)
    {
        const auto &line = lines[lineIndex];
        if (byteOffset <= line.range.endByte || lineIndex + 1 == lines.size())
        {
            float x = 0.0f;
            for (const auto &cluster : clusters)
            {
                if (cluster.lineIndex == lineIndex && cluster.range.endByte <= byteOffset)
                    x = cluster.offset + cluster.advance;
            }
            return vec2(x, lineIndex * lineHeight);
        }
    }
    return vec2(0.0f);
}

std::vector<TextSelectionRect> TextLayout::GetSelectionRects(uint32 beginByte, uint32 endByte) const
{
    UpdateIfDirty();
    beginByte = ClampToGraphemeBoundary(beginByte);
    endByte = ClampToGraphemeBoundary(endByte);
    if (beginByte > endByte)
        std::swap(beginByte, endByte);

    std::vector<TextSelectionRect> result;
    if (beginByte == endByte)
        return result;

    const float lineHeight = GetLineHeight();
    for (uint32 lineIndex = 0; lineIndex < lines.size(); ++lineIndex)
    {
        const auto &line = lines[lineIndex];
        const uint32 selectionBegin = std::max(beginByte, line.range.beginByte);
        const uint32 selectionEnd = std::min(endByte, line.range.endByte);
        if (selectionBegin >= selectionEnd)
            continue;

        const float beginX = GetCaretPosition(selectionBegin).x;
        const float endX = GetCaretPosition(selectionEnd).x;
        result.push_back({vec2(beginX, lineIndex * lineHeight), vec2(endX - beginX, lineHeight)});
    }
    return result;
}

void TextLayout::UpdateIfDirty() const
{
    if (font && fontRevision != font->GetRevision())
    {
        fontRevision = font->GetRevision();
        dirty = true;
    }
    if (!dirty)
        return;

    dirty = false;
    lines.clear();
    clusters.clear();

    uint32 lineBegin = 0;
    for (uint32 index = 0; index < text.size(); ++index)
    {
        if (text[index] == '\n')
        {
            LayoutHardLine(lineBegin, index);
            lineBegin = index + 1;
        }
    }
    LayoutHardLine(lineBegin, static_cast<uint32>(text.size()));
    BuildClusters();
}

void TextLayout::LayoutHardLine(uint32 beginByte, uint32 endByte) const
{
    const TextRange hardLine{beginByte, endByte};
    if (!wrap || beginByte == endByte)
    {
        lines.push_back({hardLine, Measure(hardLine)});
        return;
    }

    const std::string hardLineText = text.substr(beginByte, endByte - beginByte);
    ICULineBreakIterator iterator(
        wrappingPolicy == TextWrappingPolicy::PerCharacter
            ? BreakIteratorType::Charactor
            : BreakIteratorType::Line);
    iterator.SetString(std::string(hardLineText));

    std::vector<uint32> breakOffsets;
    while (true)
    {
        const int32 next = iterator.MoveToNext();
        if (next < 0)
            break;
        if (next > 0 && next <= static_cast<int32>(hardLineText.size()) &&
            (breakOffsets.empty() || breakOffsets.back() != static_cast<uint32>(next)))
        {
            breakOffsets.push_back(static_cast<uint32>(next));
        }
    }
    if (breakOffsets.empty() || breakOffsets.back() != hardLineText.size())
        breakOffsets.push_back(static_cast<uint32>(hardLineText.size()));

    uint32 relativeLineBegin = 0;
    while (relativeLineBegin < hardLineText.size())
    {
        uint32 bestEnd = relativeLineBegin;
        float bestWidth = 0.0f;

        for (uint32 breakOffset : breakOffsets)
        {
            if (breakOffset <= relativeLineBegin)
                continue;

            const TextRange candidate{beginByte + relativeLineBegin, beginByte + breakOffset};
            const float candidateWidth = Measure(candidate);
            if (candidateWidth <= wrapWidth || bestEnd == relativeLineBegin)
            {
                bestEnd = breakOffset;
                bestWidth = candidateWidth;
            }

            if (candidateWidth > wrapWidth)
                break;
        }

        if (bestEnd == relativeLineBegin)
            bestEnd = static_cast<uint32>(hardLineText.size());

        const TextRange lineRange{beginByte + relativeLineBegin, beginByte + bestEnd};
        if (bestWidth == 0.0f)
            bestWidth = Measure(lineRange);
        lines.push_back({lineRange, bestWidth});
        relativeLineBegin = bestEnd;
    }
}

float TextLayout::Measure(TextRange range) const
{
    return metrics->Measure(
        std::string_view(text).substr(range.beginByte, range.endByte - range.beginByte),
        font,
        fontSize);
}

uint32 TextLayout::ClampToGraphemeBoundary(uint32 byteOffset) const
{
    byteOffset = std::min(byteOffset, static_cast<uint32>(text.size()));
    uint32 boundary = 0;
    for (const auto &cluster : clusters)
    {
        if (byteOffset < cluster.range.endByte)
            return cluster.range.beginByte;
        boundary = cluster.range.endByte;
    }
    return boundary;
}

void TextLayout::BuildClusters() const
{
    for (uint32 lineIndex = 0; lineIndex < lines.size(); ++lineIndex)
    {
        const auto &line = lines[lineIndex];
        if (line.range.beginByte == line.range.endByte)
            continue;

        const std::string lineText = text.substr(line.range.beginByte, line.range.endByte - line.range.beginByte);
        ICULineBreakIterator iterator(BreakIteratorType::Charactor);
        iterator.SetString(std::string(lineText));

        uint32 relativeBegin = 0;
        while (true)
        {
            const int32 next = iterator.MoveToNext();
            if (next < 0 || next > static_cast<int32>(lineText.size()))
                break;
            const uint32 relativeEnd = static_cast<uint32>(next);
            if (relativeEnd <= relativeBegin)
                break;

            const float beginX = Measure({line.range.beginByte, line.range.beginByte + relativeBegin});
            const float endX = Measure({line.range.beginByte, line.range.beginByte + relativeEnd});
            clusters.push_back({
                .range = {line.range.beginByte + relativeBegin, line.range.beginByte + relativeEnd},
                .lineIndex = lineIndex,
                .offset = beginX,
                .advance = std::max(0.0f, endX - beginX),
            });
            relativeBegin = relativeEnd;
            if (relativeBegin == lineText.size())
                break;
        }

        if (line.range.endByte < text.size() && text[line.range.endByte] == '\n')
        {
            clusters.push_back({
                .range = {line.range.endByte, line.range.endByte + 1},
                .lineIndex = lineIndex,
                .offset = line.width,
                .advance = 0.0f,
            });
        }
    }
}

}
