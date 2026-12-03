#pragma once
#include "Function/UI/Slot.h"
#include "Function/UI/StyledButton.h"
#include "Function/UI/StyledText.h"

namespace Zafkiel
{
class DockTabBar;

// 可拖动的，对应一个Content的小标签
class DockTab : public StyledButton
{
  public:
    void Construct(const std::string &titleStr);

    void SetTabContent(Ref<Widget> widget)
    {
        tabContent = widget;
    }

    void SetTabTitle(const std::string &str)
    {
        tabTitleStr = str;
        tabTitle->SetText(str);
    }

    const std::string &GetTabTitle() const { return tabTitleStr; }

    Ref<Widget> GetContent() const
    {
        return tabContent;
    }

    Ref<DockTabBar> GetParent() const;

    void SetActive(bool active);
    void SetOnClose(std::function<void()> callback) { onClose = MoveTemp(callback); }
    void RequestClose();
    Ref<StyledButton> GetCloseButton() const { return closeButton; }

    Reply OnMouseButtonDown(WidgetGeometry widgetGeometry, PointerEvent &event) override;

    virtual Reply OnDragDetected(WidgetGeometry widgetGeometry, PointerEvent &event, vec2 startPosition) override;

  private:
    friend class DockTabBar;
    void SetParentTabBar(const Ref<DockTabBar> &dockTabBar)
    {
        parentTabBar = dockTabBar;
    }

    Ref<Widget> tabContent;

    std::string tabTitleStr;

    Ref<StyledText> tabTitle;
    Ref<StyledButton> closeButton;
    std::function<void()> onClose;

    WeakRef<DockTabBar> parentTabBar;
    
};

}
