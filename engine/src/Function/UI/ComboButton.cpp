#include "Function/UI/ComboButton.h"

namespace Zafkiel
{

void ComboButton::Construct(std::string buttonStyle, PopupPlacement placement,
                            PopupFocusPolicy focusPolicy)
{
    MenuAnchor::Construct();
    SetPlacement(placement);
    SetFocusPolicy(focusPolicy);

    button = CreateWidget<StyledButton>(
        ButtonClickMethod::DownAndUp, nullptr, MoveTemp(buttonStyle));
    button->SetOnClicked([this]() {
        Toggle();
        return Reply::Handled().SetKeyboardFocus(this);
    });
    SetAnchorContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[button]);
}

ComboButton *ComboButton::SetButtonContent(const SingleWidgetSlot &slot)
{
    button->SetContent(slot);
    return this;
}

ComboButton *ComboButton::SetPopupContentFactory(PopupContentFactory factory)
{
    MenuAnchor::SetPopupContentFactory(MoveTemp(factory));
    return this;
}

ComboButton *ComboButton::SetButtonStyleName(std::string styleName)
{
    button->SetStyleName(MoveTemp(styleName));
    return this;
}

ComboButton *ComboButton::SetEnabled(bool enabled)
{
    Widget::SetEnabled(enabled);
    button->SetEnabled(enabled);
    if (!enabled)
        Close();
    return this;
}

Reply ComboButton::OnKeyDown(WidgetGeometry, KeyEvent &event)
{
    if (!IsEnabled())
        return Reply::Unhandled();

    if (event.GetKeyCode() == KeyCode::Escape && IsOpen())
    {
        Close();
        return Reply::Handled();
    }
    if (event.GetKeyCode() == KeyCode::Return
        || event.GetKeyCode() == KeyCode::KpEnter
        || event.GetKeyCode() == KeyCode::Space)
    {
        Toggle();
        return Reply::Handled();
    }
    if (event.GetKeyCode() == KeyCode::Down && !IsOpen())
    {
        Open();
        return Reply::Handled();
    }
    return Reply::Unhandled();
}

Ref<StyledButton> ComboButton::GetButton() const
{
    return button;
}

bool ComboButton::Toggle()
{
    if (!IsEnabled())
        return false;
    if (IsOpen())
    {
        Close();
        return false;
    }
    return Open();
}

}
