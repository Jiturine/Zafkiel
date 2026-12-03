#pragma once

#include "Function/UI/Button.h"

namespace Zafkiel
{

enum class CheckBoxState
{
    Unchecked,
    Checked,
    Undetermined,
};

// CheckBox owns selection semantics only. Its visual representation is supplied
// by a subclass such as StyledCheckBox or by custom content.
class CheckBox : public Button
{
  public:
    void Construct(CheckBoxState initialState = CheckBoxState::Unchecked,
                   ButtonClickMethod clickMethod = ButtonClickMethod::DownAndUp);

    CheckBoxState GetCheckState() const { return checkState; }
    bool IsChecked() const { return checkState == CheckBoxState::Checked; }

    CheckBox *SetCheckState(CheckBoxState state);
    CheckBox *SetChecked(bool checked);
    CheckBox *SetOnCheckStateChanged(Delegate<void(CheckBoxState)> delegate);

  protected:
    Reply ExecuteOnClick() override;

  private:
    CheckBoxState checkState = CheckBoxState::Unchecked;
    Delegate<void(CheckBoxState)> onCheckStateChanged;
};

}
