#pragma once

#include "Function/UI/CompoundWidget.h"
#include "Function/UI/Popup.h"

namespace Zafkiel
{

class MenuAnchor : public CompoundWidget
{
  public:
    using PopupContentFactory = std::function<Ref<Widget>()>;

    void Construct() {}

    MenuAnchor *SetAnchorContent(const SingleWidgetSlot &slot)
    {
        SetContent(slot);
        return this;
    }

    MenuAnchor *SetPopupContentFactory(PopupContentFactory factory)
    {
        popupContentFactory = MoveTemp(factory);
        return this;
    }

    MenuAnchor *SetPlacement(PopupPlacement value)
    {
        placement = value;
        return this;
    }

    MenuAnchor *SetFocusPolicy(PopupFocusPolicy value)
    {
        focusPolicy = value;
        return this;
    }

    bool Open();
    void Close();
    bool IsOpen() const;

  private:
    PopupContentFactory popupContentFactory;
    PopupHandle popupHandle;
    PopupPlacement placement = PopupPlacement::BelowAnchor;
    PopupFocusPolicy focusPolicy = PopupFocusPolicy::KeepCurrent;
};

}
