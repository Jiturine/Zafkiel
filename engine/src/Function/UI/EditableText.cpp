#include "Function/UI/EditableText.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/UISystem.h"
#include "Function/UI/WidgetGeometryList.h"
#include "Platform/PlatformApplication.h"
#include <unicode/utf8.h>

namespace Zafkiel
{

namespace
{

uint32 CharacterOffsetToByteOffset(std::string_view text, int32 characterOffset)
{
    int32 index = 0;
    for (int32 count = 0; count < std::max(0, characterOffset) && index < static_cast<int32>(text.size()); ++count)
    {
        UChar32 character;
        U8_NEXT(text.data(), index, static_cast<int32>(text.size()), character);
        if (character < 0)
            break;
    }
    return static_cast<uint32>(index);
}

}

void EditableText::Construct(std::string text, Ref<Font> font, float fontSize, vec3 color, float minimumWidth)
{
    this->font = font;
    this->fontSize = std::max(0.0f, fontSize);
    this->color = color;
    this->minimumWidth = std::max(0.0f, minimumWidth);
    clipping = WidgetClipping::ClipToBounds;

    textLayout.SetFont(font);
    textLayout.SetFontSize(this->fontSize);
    textLayout.SetWrap(false);
    displayLayout.SetFont(font);
    displayLayout.SetFontSize(this->fontSize);
    displayLayout.SetWrap(false);
    SetText(MoveTemp(text));
}

void EditableText::SetText(std::string value)
{
    value.erase(std::remove(value.begin(), value.end(), '\r'), value.end());
    value.erase(std::remove(value.begin(), value.end(), '\n'), value.end());
    textLayout.SetText(MoveTemp(value));
    caretOffset = static_cast<uint32>(textLayout.GetText().size());
    selectionAnchor = caretOffset;
    ClearComposition();
    displayLayoutDirty = true;
}

EditableText *EditableText::SetFont(Ref<Font> value)
{
    if (font == value)
        return this;
    font = MoveTemp(value);
    textLayout.SetFont(font);
    displayLayout.SetFont(font);
    displayLayoutDirty = true;
    return this;
}

EditableText *EditableText::SetFontSize(float value)
{
    value = std::max(0.0f, value);
    if (fontSize == value)
        return this;
    fontSize = value;
    textLayout.SetFontSize(fontSize);
    displayLayout.SetFontSize(fontSize);
    displayLayoutDirty = true;
    return this;
}

EditableText *EditableText::SetColor(vec3 value)
{
    if (color == value)
        return this;
    color = value;
    return this;
}

EditableText *EditableText::SetMinimumWidth(float value)
{
    value = std::max(0.0f, value);
    if (minimumWidth == value)
        return this;
    minimumWidth = value;
    return this;
}

EditableText *EditableText::SetOnTextChanged(Delegate<void(const std::string &)> delegate)
{
    onTextChanged = MoveTemp(delegate);
    return this;
}

EditableText *EditableText::SetOnTextCommitted(
    Delegate<void(const std::string &, CommitReason)> delegate)
{
    onTextCommitted = MoveTemp(delegate);
    return this;
}

TextRange EditableText::GetSelection() const
{
    return {std::min(caretOffset, selectionAnchor), std::max(caretOffset, selectionAnchor)};
}

vec2 EditableText::GetDesiredSize() const
{
    if (font)
        font->EnsureGlyphs(textLayout.GetText());
    const vec2 textSize = textLayout.GetDesiredSize();
    return vec2(std::max(minimumWidth, textSize.x), std::max(fontSize * 1.5f, textSize.y));
}

uint32 EditableText::GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId)
{
    if (font)
    {
        font->EnsureGlyphs(textLayout.GetText());
        font->EnsureGlyphs(compositionText);
    }
    viewportWidth = geometry.size.x;
    UpdateDisplayLayout();
    EnsureCaretVisible(viewportWidth);

    const vec2 origin = geometry.position - vec2(horizontalScrollOffset, 0.0f);
    if (HasSelection() && compositionText.empty())
    {
        for (const auto &rect : textLayout.GetSelectionRects(GetSelection().beginByte, GetSelection().endByte))
            drawElementList.AddQuad(layerId, origin + rect.position, origin + rect.position + rect.size, vec4(0.20f, 0.45f, 0.85f, 0.55f));
    }

    drawElementList.AddText(layerId + 1, displayLayout.GetText(), font.get(), fontSize, origin, color);

    if (!compositionText.empty())
    {
        const uint32 begin = GetSelection().beginByte;
        const uint32 end = begin + static_cast<uint32>(compositionText.size());
        const vec2 start = displayLayout.GetCaretPosition(begin);
        const vec2 finish = displayLayout.GetCaretPosition(end);
        drawElementList.AddQuad(layerId + 2, origin + vec2(start.x, fontSize * 1.45f), origin + vec2(finish.x, fontSize * 1.5f), vec4(color, 1.0f));
    }

    if (HasKeyboardFocus())
    {
        const vec2 caret = displayLayout.GetCaretPosition(GetDisplayCaretOffset());
        drawElementList.AddQuad(layerId + 3, origin + caret, origin + caret + vec2(1.0f, displayLayout.GetLineHeight()), vec4(color, 1.0f));
    }

    widgetGeometryList.AddWidgetGeometry(this, geometry, drawElementList.GetCurrentClipState().rect, layerId + 3);
    if (HasKeyboardFocus())
        UISystem::Instance().UpdateTextInputMethodContext();
    return layerId + 3;
}

Reply EditableText::OnMouseButtonDown(WidgetGeometry geometry, PointerEvent &event)
{
    if (!isEnabled || event.GetEffectingButton() != MouseButton::Left)
        return Reply::Unhandled();

    ClearComposition();
    const uint32 offset = HitTest(geometry, event.GetPosition());
    caretOffset = offset;
    selectionAnchor = offset;
    selecting = true;
    return Reply::Handled().SetKeyboardFocus(this).CaptureMouse(this);
}

Reply EditableText::OnMouseMove(WidgetGeometry geometry, PointerEvent &event)
{
    if (!selecting || !HasMouseCapture())
        return Reply::Unhandled();
    caretOffset = HitTest(geometry, event.GetPosition());
    return Reply::Handled();
}

Reply EditableText::OnMouseButtonUp(WidgetGeometry, PointerEvent &event)
{
    if (event.GetEffectingButton() != MouseButton::Left || !selecting)
        return Reply::Unhandled();
    selecting = false;
    return Reply::Handled().ReleaseMouseCapture();
}

Reply EditableText::OnKeyDown(WidgetGeometry, KeyEvent &event)
{
    if (!isEnabled)
        return Reply::Unhandled();
    const bool command = event.IsControlDown() || event.IsGuiDown();
    const KeyCode key = event.GetKeyCode();

    if (command && key == KeyCode::A)
    {
        selectionAnchor = 0;
        caretOffset = static_cast<uint32>(textLayout.GetText().size());
    }
    else if (command && key == KeyCode::C)
    {
        if (HasSelection())
        {
            const auto selection = GetSelection();
            PlatformApplication::Instance().SetClipboardText(std::string_view(textLayout.GetText()).substr(selection.beginByte, selection.endByte - selection.beginByte));
        }
    }
    else if (command && key == KeyCode::X)
    {
        if (HasSelection())
        {
            const auto selection = GetSelection();
            PlatformApplication::Instance().SetClipboardText(std::string_view(textLayout.GetText()).substr(selection.beginByte, selection.endByte - selection.beginByte));
            DeleteSelection();
            NotifyTextChanged();
        }
    }
    else if (command && key == KeyCode::V)
    {
        InsertText(PlatformApplication::Instance().GetClipboardText());
    }
    else if (key == KeyCode::Left)
    {
        const uint32 target = !event.IsShiftDown() && HasSelection() ? GetSelection().beginByte : textLayout.GetPreviousGrapheme(caretOffset);
        MoveCaret(target, event.IsShiftDown());
    }
    else if (key == KeyCode::Right)
    {
        const uint32 target = !event.IsShiftDown() && HasSelection() ? GetSelection().endByte : textLayout.GetNextGrapheme(caretOffset);
        MoveCaret(target, event.IsShiftDown());
    }
    else if (key == KeyCode::Home)
        MoveCaret(0, event.IsShiftDown());
    else if (key == KeyCode::End)
        MoveCaret(static_cast<uint32>(textLayout.GetText().size()), event.IsShiftDown());
    else if (key == KeyCode::Backspace)
    {
        const std::string previousText = textLayout.GetText();
        if (!HasSelection())
            selectionAnchor = textLayout.GetPreviousGrapheme(caretOffset);
        DeleteSelection();
        if (textLayout.GetText() != previousText)
            NotifyTextChanged();
    }
    else if (key == KeyCode::Delete)
    {
        const std::string previousText = textLayout.GetText();
        if (!HasSelection())
            selectionAnchor = textLayout.GetNextGrapheme(caretOffset);
        DeleteSelection();
        if (textLayout.GetText() != previousText)
            NotifyTextChanged();
    }
    else if (key == KeyCode::Escape)
        return Reply::Handled().ClearKeyboardFocus();
    else if (key == KeyCode::Return || key == KeyCode::KpEnter)
    {
        if (onTextCommitted.IsBound())
            onTextCommitted.Execute(textLayout.GetText(), CommitReason::Enter);
        return Reply::Handled();
    }
    else
        return Reply::Unhandled();

    ClearComposition();
    EnsureCaretVisible(viewportWidth);
    return Reply::Handled();
}

Reply EditableText::OnTextInput(WidgetGeometry, TextInputEvent &event)
{
    if (!isEnabled)
        return Reply::Unhandled();
    InsertText(event.GetText());
    EnsureCaretVisible(viewportWidth);
    return Reply::Handled();
}

void EditableText::OnKeyboardFocusLost()
{
    selecting = false;
    ClearComposition();
    if (onTextCommitted.IsBound())
        onTextCommitted.Execute(textLayout.GetText(), CommitReason::FocusLost);
}

CursorReply EditableText::OnCursorQuery(WidgetGeometry, PointerEvent &)
{
    return CursorReply::Cursor(CursorType::TextEditBeam);
}

void EditableText::OnTextComposition(const TextCompositionEvent &event)
{
    compositionText = event.GetText();
    compositionSelectionStart = event.GetSelectionStart();
    compositionSelectionLength = event.GetSelectionLength();
    displayLayoutDirty = true;
    EnsureCaretVisible(viewportWidth);
}

TextInputArea EditableText::GetTextInputArea() const
{
    UpdateDisplayLayout();
    const WidgetGeometry geometry = GetPaintGeometry();
    const vec2 caret = displayLayout.GetCaretPosition(GetDisplayCaretOffset());
    return {
        .position = ivec2(geometry.position),
        .size = ivec2(geometry.size),
        .cursorOffset = static_cast<int32>(std::max(0.0f, caret.x - horizontalScrollOffset)),
    };
}

void EditableText::DeleteSelection()
{
    if (!HasSelection())
        return;
    const auto selection = GetSelection();
    std::string text = textLayout.GetText();
    text.erase(selection.beginByte, selection.endByte - selection.beginByte);
    textLayout.SetText(MoveTemp(text));
    caretOffset = selection.beginByte;
    selectionAnchor = caretOffset;
    displayLayoutDirty = true;
}

void EditableText::InsertText(std::string_view insertedText)
{
    const std::string previousText = textLayout.GetText();
    std::string filtered(insertedText);
    filtered.erase(std::remove(filtered.begin(), filtered.end(), '\r'), filtered.end());
    filtered.erase(std::remove(filtered.begin(), filtered.end(), '\n'), filtered.end());
    ClearComposition();
    DeleteSelection();
    if (filtered.empty())
    {
        if (textLayout.GetText() != previousText)
            NotifyTextChanged();
        return;
    }

    std::string text = textLayout.GetText();
    text.insert(caretOffset, filtered);
    textLayout.SetText(MoveTemp(text));
    caretOffset += static_cast<uint32>(filtered.size());
    selectionAnchor = caretOffset;
    displayLayoutDirty = true;
    NotifyTextChanged();
}

void EditableText::NotifyTextChanged()
{
    if (onTextChanged.IsBound())
        onTextChanged.Execute(textLayout.GetText());
}

void EditableText::MoveCaret(uint32 newOffset, bool extendSelection)
{
    caretOffset = std::min(newOffset, static_cast<uint32>(textLayout.GetText().size()));
    if (!extendSelection)
        selectionAnchor = caretOffset;
}

uint32 EditableText::HitTest(WidgetGeometry geometry, vec2 screenPosition) const
{
    return textLayout.HitTest(screenPosition - geometry.position + vec2(horizontalScrollOffset, 0.0f));
}

void EditableText::ClearComposition()
{
    if (compositionText.empty() && compositionSelectionStart == 0 && compositionSelectionLength == 0)
        return;
    compositionText.clear();
    compositionSelectionStart = 0;
    compositionSelectionLength = 0;
    displayLayoutDirty = true;
}

void EditableText::UpdateDisplayLayout() const
{
    if (!displayLayoutDirty)
        return;
    std::string displayText = textLayout.GetText();
    if (!compositionText.empty())
    {
        const auto selection = GetSelection();
        displayText.replace(selection.beginByte, selection.endByte - selection.beginByte, compositionText);
    }
    displayLayout.SetText(MoveTemp(displayText));
    displayLayoutDirty = false;
}

uint32 EditableText::GetDisplayCaretOffset() const
{
    if (compositionText.empty())
        return caretOffset;
    const uint32 compositionCaret = CharacterOffsetToByteOffset(compositionText, compositionSelectionStart + compositionSelectionLength);
    return GetSelection().beginByte + compositionCaret;
}

void EditableText::EnsureCaretVisible(float width) const
{
    if (width <= 0.0f)
        return;
    UpdateDisplayLayout();
    const float caretX = displayLayout.GetCaretPosition(GetDisplayCaretOffset()).x;
    if (caretX < horizontalScrollOffset)
        horizontalScrollOffset = caretX;
    else if (caretX > horizontalScrollOffset + width - 1.0f)
        horizontalScrollOffset = caretX - width + 1.0f;
    const float contentWidth = displayLayout.GetDesiredSize().x;
    horizontalScrollOffset = std::clamp(horizontalScrollOffset, 0.0f, std::max(0.0f, contentWidth - width));
}

}
