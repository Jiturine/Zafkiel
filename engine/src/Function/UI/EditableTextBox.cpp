#include "Function/UI/EditableTextBox.h"

#include "Function/UI/DrawElementList.h"
#include "Function/UI/LayoutUtils.h"
#include "Function/UI/WidgetGeometryList.h"

namespace Zafkiel
{

namespace
{
const EditableTextBoxStyle EmptyEditableTextBoxStyle;
}

void EditableTextBox::Construct(std::string text, std::string inStyleName, Ref<Theme> theme)
{
    styleName = MoveTemp(inStyleName);
    SetTheme(MoveTemp(theme));
    editableText = CreateWidget<EditableText>(MoveTemp(text), nullptr, 16.0f, vec3(1.0f), 0.0f);
    SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[editableText]);
}

uint32 EditableTextBox::GenerateDrawElements(WidgetGeometry geometry,
                                             DrawElementList &drawElementList,
                                             WidgetGeometryList &widgetGeometryList,
                                             uint32 layerId)
{
    ApplyResolvedStyle();
    const Brush &brush = GetCurrentBrush();
    brush.Draw(drawElementList, layerId, geometry);
    widgetGeometryList.AddWidgetGeometry(this, geometry, drawElementList.GetCurrentClipState().rect, layerId);
    return CompoundWidget::GenerateDrawElements(
        geometry, drawElementList, widgetGeometryList, brush.IsDrawable() ? layerId + 1 : layerId);
}

void EditableTextBox::ArrangeChildren(WidgetGeometry geometry,
                                      std::vector<ArrangedWidget> &arrangedChildren) const
{
    arrangedChildren.clear();
    if (!content.IsValid())
        return;
    ApplyResolvedStyle();
    SingleWidgetSlot styledContent = content;
    if (const EditableTextBoxStyle *style = GetResolvedStyle())
        styledContent.padding = style->contentPadding;
    arrangedChildren.push_back(LayoutUtils::ArrangeSingleChild(styledContent, geometry));
}

vec2 EditableTextBox::GetDesiredSize() const
{
    ApplyResolvedStyle();
    const EditableTextBoxStyle *style = GetResolvedStyle();
    const Padding padding = style ? style->contentPadding : Padding{};
    vec2 desired = editableText ? editableText->GetDesiredSize() : vec2(0.0f);
    desired = desired + vec2(padding.left + padding.right, padding.top + padding.bottom);
    if (style)
    {
        desired.x = std::max(desired.x, style->minimumSize.x);
        desired.y = std::max(desired.y, style->minimumSize.y);
    }
    return desired;
}

Reply EditableTextBox::OnMouseEnter(WidgetGeometry, PointerEvent &)
{
    isHovered = true;
    return Reply::Unhandled();
}

Reply EditableTextBox::OnMouseLeave(WidgetGeometry, PointerEvent &)
{
    isHovered = false;
    return Reply::Unhandled();
}

EditableTextBox *EditableTextBox::SetTheme(Ref<Theme> inTheme)
{
    Widget::SetTheme(MoveTemp(inTheme));
    return this;
}

EditableTextBox *EditableTextBox::SetStyleName(std::string name)
{
    styleName = MoveTemp(name);
    return this;
}

EditableTextBox *EditableTextBox::SetStyle(EditableTextBoxStyle style)
{
    styleOverride = MoveTemp(style);
    hasStyleOverride = true;
    return this;
}

EditableTextBox *EditableTextBox::ClearStyleOverride()
{
    hasStyleOverride = false;
    return this;
}

EditableTextBox *EditableTextBox::SetText(std::string text)
{
    editableText->SetText(MoveTemp(text));
    return this;
}

EditableTextBox *EditableTextBox::SetOnTextChanged(
    Delegate<void(const std::string &)> delegate)
{
    editableText->SetOnTextChanged(MoveTemp(delegate));
    return this;
}

EditableTextBox *EditableTextBox::SetOnTextCommitted(
    Delegate<void(const std::string &, EditableText::CommitReason)> delegate)
{
    editableText->SetOnTextCommitted(MoveTemp(delegate));
    return this;
}

const std::string &EditableTextBox::GetText() const
{
    return editableText->GetText();
}

const EditableTextBoxStyle *EditableTextBox::GetResolvedStyle() const
{
    if (hasStyleOverride)
        return &styleOverride;
    Ref<Theme> resolvedTheme = ResolveTheme();
    return resolvedTheme ? resolvedTheme->FindStyle<EditableTextBoxStyle>(styleName) : nullptr;
}

const Brush &EditableTextBox::GetCurrentBrush() const
{
    const EditableTextBoxStyle *style = GetResolvedStyle();
    if (!style)
        return EmptyEditableTextBoxStyle.normal;
    if (!IsEnabled())
        return style->disabled;
    if (editableText && editableText->HasKeyboardFocus())
        return style->focused;
    if (isHovered)
        return style->hovered;
    return style->normal;
}

void EditableTextBox::ApplyResolvedStyle() const
{
    if (!editableText)
        return;
    if (const EditableTextBoxStyle *style = GetResolvedStyle())
    {
        editableText->SetFont(style->text.font)
            ->SetFontSize(style->text.fontSize)
            ->SetColor(style->text.color)
            ->SetMinimumWidth(0.0f);
    }
    editableText->SetEnabled(IsEnabled());
}

}
