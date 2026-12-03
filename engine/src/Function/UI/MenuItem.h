#pragma once

#include "Function/UI/StyledButton.h"
#include "Function/UI/Popup.h"
#include "Function/UI/UIAction.h"

namespace Zafkiel
{

class MenuItem : public StyledButton
{
  public:
    using SubMenuFactory = std::function<Ref<Widget>()>;

    void Construct(UIAction action = {}, SubMenuFactory subMenuFactory = {},
                   std::string styleName = "MenuItem");

    Reply OnMouseButtonDown(WidgetGeometry geometry, PointerEvent &event) override;
    Reply OnMouseEnter(WidgetGeometry geometry, PointerEvent &event) override;

    bool CanExecute() const { return action.CanExecute(); }
    bool IsChecked() const { return action.IsChecked(); }
    bool HasSubMenu() const { return static_cast<bool>(subMenuFactory); }
    bool IsSubMenuOpen() const { return subMenuHandle.IsOpen(); }

    void OpenSubMenu();
    void CloseSubMenu();

  private:
    Reply Activate();

    UIAction action;
    SubMenuFactory subMenuFactory;
    PopupHandle subMenuHandle;
};

}
