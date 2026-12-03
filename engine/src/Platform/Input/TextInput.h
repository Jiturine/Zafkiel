#pragma once

namespace Zafkiel
{

struct TextInputArea
{
    // Window-coordinate pixels used by the platform to position its IME UI.
    ivec2 position = ivec2(0);

    ivec2 size = ivec2(0);

    int32 cursorOffset = 0;
};

class TextCompositionEvent
{
  public:
    TextCompositionEvent(std::string text, int32 selectionStart, int32 selectionLength)
        : text(MoveTemp(text)), selectionStart(selectionStart), selectionLength(selectionLength) {}

    const std::string &GetText() const { return text; }

    // SDL reports these offsets in UTF-8 characters, not bytes.
    int32 GetSelectionStart() const { return selectionStart; }

    int32 GetSelectionLength() const { return selectionLength; }

  private:
    std::string text;

    int32 selectionStart;

    int32 selectionLength;
};

}
