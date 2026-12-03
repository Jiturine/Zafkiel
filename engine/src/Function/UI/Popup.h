#pragma once

#include "Function/UI/Widget.h"

namespace Zafkiel
{

class UISystem;
class Window;

enum class PopupPlacement
{
    BelowAnchor,
    AboveAnchor,
    RightOfAnchor,
    LeftOfAnchor,
    AtPosition,
};

enum class PopupFocusPolicy
{
    KeepCurrent,
    FocusPopup,
};

struct PopupDesc
{
    Ref<Widget> owner;
    Ref<Widget> content;
    WidgetGeometry anchorGeometry{};
    PopupPlacement placement = PopupPlacement::BelowAnchor;
    PopupFocusPolicy focusPolicy = PopupFocusPolicy::KeepCurrent;
    bool dismissOnClickOutside = true;
    bool dismissOnOwnerClick = true;
    bool dismissOnEscape = true;
};

class PopupHandle
{
  public:
    PopupHandle() = default;

    bool IsValid() const { return manager != nullptr && id != 0 && !managerLifetime.expired(); }
    bool IsOpen() const;
    void Dismiss() const;

    uint64 GetId() const { return id; }

  private:
    friend class UISystem;

    PopupHandle(UISystem *manager, uint64 id, const std::shared_ptr<void> &managerLifetime)
        : manager(manager), id(id), managerLifetime(managerLifetime) {}

    UISystem *manager = nullptr;
    uint64 id = 0;
    std::weak_ptr<void> managerLifetime;
};

}
