#include "Function/UI/CheckBox.h"

namespace Zafkiel
{

void CheckBox::Construct(CheckBoxState initialState, ButtonClickMethod clickMethod)
{
    Button::Construct(clickMethod);
    checkState = initialState;
}

CheckBox *CheckBox::SetCheckState(CheckBoxState state)
{
    checkState = state;
    return this;
}

CheckBox *CheckBox::SetChecked(bool checked)
{
    return SetCheckState(checked ? CheckBoxState::Checked : CheckBoxState::Unchecked);
}

CheckBox *CheckBox::SetOnCheckStateChanged(Delegate<void(CheckBoxState)> delegate)
{
    onCheckStateChanged = MoveTemp(delegate);
    return this;
}

Reply CheckBox::ExecuteOnClick()
{
    checkState = checkState == CheckBoxState::Checked
        ? CheckBoxState::Unchecked
        : CheckBoxState::Checked;

    if (onCheckStateChanged.IsBound())
        onCheckStateChanged.Execute(checkState);

    return Button::ExecuteOnClick();
}

}
