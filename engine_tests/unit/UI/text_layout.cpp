#include <catch2/catch_test_macros.hpp>

#include <Function/UI/TextLayout.h>
#include <unicode/utf8.h>

using namespace Zafkiel;

namespace
{

class FixedTextMetrics : public ITextLayoutMetrics
{
  public:
    float Measure(std::string_view text, const Ref<Font> &, float fontSize) const override
    {
        int32 index = 0;
        int32 characterCount = 0;
        while (index < static_cast<int32>(text.size()))
        {
            UChar32 character;
            U8_NEXT(text.data(), index, static_cast<int32>(text.size()), character);
            if (character < 0)
                break;
            ++characterCount;
        }
        return characterCount * fontSize;
    }

    float GetLineHeight(const Ref<Font> &, float fontSize) const override
    {
        return fontSize * 2.0f;
    }
};

TextLayout MakeLayout(std::string text, float wrapWidth = 100.0f)
{
    TextLayout layout(std::make_unique<FixedTextMetrics>());
    layout.SetFontSize(1.0f);
    layout.SetWrapWidth(wrapWidth);
    layout.SetText(MoveTemp(text));
    return layout;
}

std::string_view GetLineText(const TextLayout &layout, const TextLayoutLine &line)
{
    return std::string_view(layout.GetText()).substr(
        line.range.beginByte,
        line.range.endByte - line.range.beginByte);
}

}

TEST_CASE("UI text layout preserves empty lines and trailing newlines")
{
    auto empty = MakeLayout("");
    REQUIRE(empty.GetLines().size() == 1);
    REQUIRE(empty.GetLines()[0].range == TextRange{0, 0});

    auto layout = MakeLayout("a\n");
    REQUIRE(layout.GetLines().size() == 2);
    REQUIRE(GetLineText(layout, layout.GetLines()[0]) == "a");
    REQUIRE(GetLineText(layout, layout.GetLines()[1]).empty());
    REQUIRE(layout.GetDesiredSize() == vec2(1.0f, 4.0f));
}

TEST_CASE("UI text layout wraps at complete line-break candidates")
{
    auto layout = MakeLayout("aa bb", 3.0f);
    layout.SetWrap(true);

    REQUIRE(layout.GetLines().size() == 2);
    REQUIRE(GetLineText(layout, layout.GetLines()[0]) == "aa ");
    REQUIRE(GetLineText(layout, layout.GetLines()[1]) == "bb");
    REQUIRE(layout.GetLines()[0].width == 3.0f);
}

TEST_CASE("UI text layout keeps an oversized candidate intact")
{
    auto layout = MakeLayout("abcdef", 3.0f);
    layout.SetWrap(true);

    REQUIRE(layout.GetLines().size() == 1);
    REQUIRE(GetLineText(layout, layout.GetLines()[0]) == "abcdef");
}

TEST_CASE("UI text layout per-character wrapping preserves UTF-8 boundaries")
{
    auto layout = MakeLayout("你a😀", 1.0f);
    layout.SetWrap(true);
    layout.SetWrappingPolicy(TextWrappingPolicy::PerCharacter);

    REQUIRE(layout.GetLines().size() == 3);
    REQUIRE(GetLineText(layout, layout.GetLines()[0]) == "你");
    REQUIRE(GetLineText(layout, layout.GetLines()[1]) == "a");
    REQUIRE(GetLineText(layout, layout.GetLines()[2]) == "😀");

    uint32 previousEnd = 0;
    for (const auto &line : layout.GetLines())
    {
        REQUIRE(line.range.beginByte == previousEnd);
        REQUIRE(line.range.endByte >= line.range.beginByte);
        REQUIRE(line.range.endByte <= layout.GetText().size());
        previousEnd = line.range.endByte;
    }
    REQUIRE(previousEnd == layout.GetText().size());
}

TEST_CASE("UI text layout invalidates cached lines when properties change")
{
    auto layout = MakeLayout("abcd", 4.0f);
    layout.SetWrap(true);
    layout.SetWrappingPolicy(TextWrappingPolicy::PerCharacter);
    REQUIRE(layout.GetLines().size() == 1);

    layout.SetWrapWidth(2.0f);
    REQUIRE(layout.GetLines().size() == 2);

    layout.SetFontSize(2.0f);
    REQUIRE(layout.GetLines().size() == 4);

    layout.SetText("x");
    REQUIRE(layout.GetLines().size() == 1);
    REQUIRE(GetLineText(layout, layout.GetLines()[0]) == "x");
}

TEST_CASE("UI text layout exposes grapheme-safe caret navigation")
{
    auto layout = MakeLayout("a你👨‍👩‍👧‍👦b");
    const auto &clusters = layout.GetClusters();

    REQUIRE(clusters.size() == 4);
    REQUIRE(layout.GetNextGrapheme(0) == 1);
    REQUIRE(layout.GetNextGrapheme(1) == 4);
    REQUIRE(layout.GetPreviousGrapheme(layout.GetText().size()) == clusters.back().range.beginByte);

    const uint32 familyBegin = clusters[2].range.beginByte;
    const uint32 familyEnd = clusters[2].range.endByte;
    REQUIRE(familyEnd - familyBegin > 4);
    REQUIRE(layout.GetNextGrapheme(familyBegin) == familyEnd);
    REQUIRE(layout.GetPreviousGrapheme(familyEnd) == familyBegin);
}

TEST_CASE("UI text layout hit testing chooses the nearest grapheme boundary")
{
    auto layout = MakeLayout("abc");

    REQUIRE(layout.HitTest(vec2(-1.0f, 0.0f)) == 0);
    REQUIRE(layout.HitTest(vec2(0.49f, 0.0f)) == 0);
    REQUIRE(layout.HitTest(vec2(0.51f, 0.0f)) == 1);
    REQUIRE(layout.HitTest(vec2(100.0f, 0.0f)) == 3);
    REQUIRE(layout.GetCaretPosition(2) == vec2(2.0f, 0.0f));
}

TEST_CASE("UI text layout produces per-line selection rectangles")
{
    auto layout = MakeLayout("ab\ncd");
    const auto rects = layout.GetSelectionRects(1, 4);

    REQUIRE(rects.size() == 2);
    REQUIRE(rects[0].position == vec2(1.0f, 0.0f));
    REQUIRE(rects[0].size == vec2(1.0f, 2.0f));
    REQUIRE(rects[1].position == vec2(0.0f, 2.0f));
    REQUIRE(rects[1].size == vec2(1.0f, 2.0f));
}
