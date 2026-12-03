#pragma once

#include "Function/UI/CompoundWidget.h"
#include "Function/UI/StyledButton.h"
#include "Function/UI/MenuAnchor.h"

namespace Zafkiel
{

class Panel;

class EditorMenuBarButton : public StyledButton
{
  public:
    void Construct()
    {
        StyledButton::Construct(ButtonClickMethod::DownAndUp, nullptr, "Editor.MenuBar.Button");
    }

    Reply OnMouseEnter(WidgetGeometry geometry, PointerEvent &event) override
    {
        if (onHovered)
            onHovered();
        return StyledButton::OnMouseEnter(geometry, event);
    }

    void SetOnHovered(std::function<void()> callback) { onHovered = MoveTemp(callback); }

  private:
    std::function<void()> onHovered;
};

class EditorMenuBar : public CompoundWidget
{
  public:
    using MenuContentFactory = std::function<Ref<Widget>()>;

    void Construct();

    EditorMenuBar *AddMenu(std::string title, MenuContentFactory contentFactory);

    void OpenMenu(size_t index);
    void ToggleMenu(size_t index);
    void CloseMenu();
    bool HasOpenMenu() const;

  private:
    struct MenuEntry
    {
        Ref<MenuAnchor> anchor;
        Ref<EditorMenuBarButton> button;
    };

    int32 FindOpenMenuIndex() const;

    Ref<Panel> menuPanel;
    std::vector<MenuEntry> menus;

    static constexpr int32 INDEX_NONE = -1;
};

}
