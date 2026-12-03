#include "Function/UI/MenuItem.h"
#include "Function/UI/UISystem.h"

namespace Zafkiel
{

void MenuItem::Construct(UIAction action, SubMenuFactory subMenuFactory, std::string styleName)
{
    StyledButton::Construct(ButtonClickMethod::DownAndUp, nullptr, MoveTemp(styleName));
    this->action = MoveTemp(action);
    this->subMenuFactory = MoveTemp(subMenuFactory);
    SetOnClicked([this]() { return Activate(); });
}

Reply MenuItem::OnMouseButtonDown(WidgetGeometry geometry, PointerEvent &event)
{
    if (!CanExecute() && !HasSubMenu())
        return Reply::Handled();
    return StyledButton::OnMouseButtonDown(geometry, event);
}

Reply MenuItem::OnMouseEnter(WidgetGeometry geometry, PointerEvent &event)
{
    if (HasSubMenu())
        OpenSubMenu();
    else if (Ref<Window> window = UISystem::Instance().FindWindowForWidget(this))
        UISystem::Instance().DismissPopupDescendantsOf(this);
    return StyledButton::OnMouseEnter(geometry, event);
}

void MenuItem::OpenSubMenu()
{
    if (subMenuHandle.IsOpen() || !subMenuFactory)
        return;

    Ref<Widget> content = subMenuFactory();
    Ref<Window> window = UISystem::Instance().FindWindowForWidget(this);
    if (!content || !window)
        return;

    subMenuHandle = UISystem::Instance().OpenPopup(window, {
        .owner = this,
        .content = content,
        .anchorGeometry = GetPaintGeometry(),
        .placement = PopupPlacement::RightOfAnchor,
        .dismissOnOwnerClick = false,
    });
}

void MenuItem::CloseSubMenu()
{
    subMenuHandle.Dismiss();
}

Reply MenuItem::Activate()
{
    if (HasSubMenu())
    {
        OpenSubMenu();
        return Reply::Handled();
    }

    if (!CanExecute())
        return Reply::Handled();

    action.Execute();
    if (Ref<Window> window = UISystem::Instance().FindWindowForWidget(this))
        UISystem::Instance().DismissAllPopups(window);
    return Reply::Handled();
}

}
