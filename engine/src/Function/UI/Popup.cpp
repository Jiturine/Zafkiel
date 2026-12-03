#include "Function/UI/Popup.h"
#include "Function/UI/UISystem.h"

namespace Zafkiel
{

bool PopupHandle::IsOpen() const
{
    return IsValid() && manager->IsPopupOpen(*this);
}

void PopupHandle::Dismiss() const
{
    if (IsValid())
        manager->DismissPopup(*this);
}

}
