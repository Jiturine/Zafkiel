#pragma once
#include "Function/Render/Font.h"

namespace Zafkiel
{

enum class TextWrappingPolicy
{
    Default,
    PerCharacter,
};

struct TextRange
{
    uint32 beginByte = 0;
    uint32 endByte = 0;

    bool operator==(const TextRange &) const = default;
};

struct TextLayoutLine
{
    TextRange range;
    float width = 0.0f;
};

struct TextLayoutCluster
{
    TextRange range;
    uint32 lineIndex = 0;
    float offset = 0.0f;
    float advance = 0.0f;
};

struct TextSelectionRect
{
    vec2 position = vec2(0.0f);
    vec2 size = vec2(0.0f);
};

class ITextLayoutMetrics
{
  public:
    virtual ~ITextLayoutMetrics() = default;

    virtual float Measure(std::string_view text, const Ref<Font> &font, float fontSize) const = 0;

    virtual float GetLineHeight(const Ref<Font> &font, float fontSize) const = 0;
};

class TextLayout
{
  public:
    TextLayout();

    explicit TextLayout(std::unique_ptr<ITextLayoutMetrics> metrics);

    void SetText(std::string value);

    void SetFont(const Ref<Font> &value);

    void SetFontSize(float value);

    void SetWrap(bool value);

    void SetWrapWidth(float value);

    void SetWrappingPolicy(TextWrappingPolicy value);

    const std::string &GetText() const { return text; }

    const std::vector<TextLayoutLine> &GetLines() const;

    const std::vector<TextLayoutCluster> &GetClusters() const;

    vec2 GetDesiredSize() const;

    float GetLineHeight() const;

    uint32 GetPreviousGrapheme(uint32 byteOffset) const;

    uint32 GetNextGrapheme(uint32 byteOffset) const;

    uint32 HitTest(vec2 position) const;

    vec2 GetCaretPosition(uint32 byteOffset) const;

    std::vector<TextSelectionRect> GetSelectionRects(uint32 beginByte, uint32 endByte) const;

  private:
    void UpdateIfDirty() const;

    void LayoutHardLine(uint32 beginByte, uint32 endByte) const;

    float Measure(TextRange range) const;

    uint32 ClampToGraphemeBoundary(uint32 byteOffset) const;

    void BuildClusters() const;

    std::unique_ptr<ITextLayoutMetrics> metrics;

    std::string text;

    Ref<Font> font;

    float fontSize = 0.0f;

    bool wrap = false;

    float wrapWidth = 0.0f;

    TextWrappingPolicy wrappingPolicy = TextWrappingPolicy::Default;

    mutable bool dirty = true;

    mutable std::vector<TextLayoutLine> lines;

    mutable std::vector<TextLayoutCluster> clusters;

    mutable uint64 fontRevision = 0;
};

}
