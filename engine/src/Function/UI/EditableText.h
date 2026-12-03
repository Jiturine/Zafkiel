#pragma once
#include "Function/UI/TextInputMethodContext.h"
#include "Function/UI/TextLayout.h"
#include "Function/UI/Widget.h"

namespace Zafkiel
{

class EditableText : public Widget, public TextInputMethodContext
{
  public:
    enum class CommitReason
    {
        Enter,
        FocusLost,
    };

    void Construct(std::string text, Ref<Font> font, float fontSize, vec3 color, float minimumWidth = 100.0f);

    void SetText(std::string value);

    EditableText *SetFont(Ref<Font> value);
    EditableText *SetFontSize(float value);
    EditableText *SetColor(vec3 value);
    EditableText *SetMinimumWidth(float value);
    EditableText *SetOnTextChanged(Delegate<void(const std::string &)> delegate);
    EditableText *SetOnTextCommitted(Delegate<void(const std::string &, CommitReason)> delegate);

    const std::string &GetText() const { return textLayout.GetText(); }

    uint32 GetCaretOffset() const { return caretOffset; }

    TextRange GetSelection() const;

    const std::string &GetCompositionText() const { return compositionText; }

    virtual vec2 GetDesiredSize() const override;

    virtual uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) override;

    virtual Reply OnMouseButtonDown(WidgetGeometry widgetGeometry, PointerEvent &event) override;

    virtual Reply OnMouseMove(WidgetGeometry widgetGeometry, PointerEvent &event) override;

    virtual Reply OnMouseButtonUp(WidgetGeometry widgetGeometry, PointerEvent &event) override;

    virtual void OnMouseCaptureLost() override { selecting = false; }

    virtual Reply OnKeyDown(WidgetGeometry widgetGeometry, KeyEvent &event) override;

    virtual Reply OnTextInput(WidgetGeometry widgetGeometry, TextInputEvent &event) override;

    virtual void OnKeyboardFocusLost() override;

    virtual CursorReply OnCursorQuery(WidgetGeometry widgetGeometry, PointerEvent &event) override;

    virtual TextInputMethodContext *GetTextInputMethodContext() override { return this; }

    virtual void OnTextComposition(const TextCompositionEvent &event) override;

    virtual TextInputArea GetTextInputArea() const override;

  private:
    bool HasSelection() const { return caretOffset != selectionAnchor; }

    void DeleteSelection();

    void InsertText(std::string_view text);

    void MoveCaret(uint32 newOffset, bool extendSelection);

    uint32 HitTest(WidgetGeometry geometry, vec2 screenPosition) const;

    void ClearComposition();

    void UpdateDisplayLayout() const;

    uint32 GetDisplayCaretOffset() const;

    void EnsureCaretVisible(float viewportWidth) const;

    void NotifyTextChanged();

    TextLayout textLayout;

    mutable TextLayout displayLayout;

    Ref<Font> font;

    float fontSize = 0.0f;

    vec3 color = vec3(1.0f);

    float minimumWidth = 100.0f;

    uint32 caretOffset = 0;

    uint32 selectionAnchor = 0;

    std::string compositionText;

    int32 compositionSelectionStart = 0;

    int32 compositionSelectionLength = 0;

    mutable float horizontalScrollOffset = 0.0f;

    mutable float viewportWidth = 0.0f;

    mutable bool displayLayoutDirty = true;

    bool selecting = false;

    Delegate<void(const std::string &)> onTextChanged;

    Delegate<void(const std::string &, CommitReason)> onTextCommitted;
};

}
