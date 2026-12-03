#pragma once

#include "Function/UI/CompoundWidget.h"
#include "Function/UI/EditableText.h"
#include "Function/UI/Style.h"

namespace Zafkiel
{

class EditableTextBox : public CompoundWidget
{
  public:
    void Construct(std::string text = {}, std::string styleName = "EditableTextBox",
                   Ref<Theme> theme = nullptr);

    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElementList,
                                WidgetGeometryList &widgetGeometryList, uint32 layerId) override;
    void ArrangeChildren(WidgetGeometry geometry,
                         std::vector<ArrangedWidget> &arrangedChildren) const override;
    vec2 GetDesiredSize() const override;

    Reply OnMouseEnter(WidgetGeometry geometry, PointerEvent &event) override;
    Reply OnMouseLeave(WidgetGeometry geometry, PointerEvent &event) override;

    EditableTextBox *SetTheme(Ref<Theme> inTheme) override;
    EditableTextBox *SetStyleName(std::string name);
    EditableTextBox *SetStyle(EditableTextBoxStyle style);
    EditableTextBox *ClearStyleOverride();
    EditableTextBox *SetText(std::string text);
    EditableTextBox *SetOnTextChanged(Delegate<void(const std::string &)> delegate);
    EditableTextBox *SetOnTextCommitted(
        Delegate<void(const std::string &, EditableText::CommitReason)> delegate);

    const std::string &GetText() const;
    Ref<EditableText> GetEditableText() const { return editableText; }
    const EditableTextBoxStyle *GetResolvedStyle() const;
    const Brush &GetCurrentBrush() const;

  private:
    void ApplyResolvedStyle() const;

    Ref<EditableText> editableText;
    std::string styleName = "EditableTextBox";
    EditableTextBoxStyle styleOverride;
    bool hasStyleOverride = false;
    bool isHovered = false;
};

}
