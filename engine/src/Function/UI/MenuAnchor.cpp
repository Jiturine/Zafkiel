#include "Function/UI/MenuAnchor.h"
#include "Function/UI/UISystem.h"

namespace Zafkiel
{

bool MenuAnchor::Open()
{
    if (IsOpen() || !popupContentFactory)
        return IsOpen();

    Ref<Widget> popupContent = popupContentFactory();
    Ref<Window> window = UISystem::Instance().FindWindowForWidget(this);
    if (!popupContent || !window)
        return false;

    popupHandle = UISystem::Instance().OpenPopup(window, {
        .owner = this,
        .content = popupContent,
        .anchorGeometry = GetPaintGeometry(),
        .placement = placement,
        .focusPolicy = focusPolicy,
        .dismissOnOwnerClick = false,
    });
    return popupHandle.IsOpen();
}

void MenuAnchor::Close()
{
    popupHandle.Dismiss();
}

bool MenuAnchor::IsOpen() const
{
    return popupHandle.IsOpen();
}

}
