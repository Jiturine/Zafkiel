#pragma once

#include "Function/UI/MenuAnchor.h"
#include "Function/UI/StyledButton.h"

namespace Zafkiel
{

class ComboButton : public MenuAnchor
{
  public:
    void Construct(std::string buttonStyle = "ComboButton",
                   PopupPlacement placement = PopupPlacement::BelowAnchor,
                   PopupFocusPolicy focusPolicy = PopupFocusPolicy::KeepCurrent);

    ComboButton *SetButtonContent(const SingleWidgetSlot &slot);
    ComboButton *SetPopupContentFactory(PopupContentFactory factory);
    ComboButton *SetButtonStyleName(std::string styleName);
    ComboButton *SetEnabled(bool enabled) override;

    Reply OnKeyDown(WidgetGeometry geometry, KeyEvent &event) override;

    Ref<StyledButton> GetButton() const;
    bool Toggle();

  private:
    Ref<StyledButton> button;
};

}
