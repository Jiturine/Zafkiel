#include "editor/Function/UI/EditorMenuBar.h"

#include "Function/UI/Panel.h"
#include "Function/UI/StyledBox.h"
#include "Function/UI/StyledText.h"
#include "editor/Function/UI/EditorTheme.h"

namespace Zafkiel
{

void EditorMenuBar::Construct()
{
    menuPanel = CreateWidget<Panel>();
    menuPanel->SetLayoutRule(LayoutRule::Horizontal)
        ->SetSpace({.horizontal = 2.0f});

    auto background = CreateWidget<StyledBox>(EditorStyleNames::MenuBar);
    background->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[menuPanel]);
    SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[background]);
}

EditorMenuBar *EditorMenuBar::AddMenu(std::string title, MenuContentFactory contentFactory)
{
    const size_t index = menus.size();
    auto label = CreateWidget<StyledText>(MoveTemp(title), EditorStyleNames::MenuBarText);

    auto button = CreateWidget<EditorMenuBarButton>();
    button->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Center)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)[label]);

    auto anchor = CreateWidget<MenuAnchor>();
    anchor->SetAnchorContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[button]);
    anchor->SetPopupContentFactory(MoveTemp(contentFactory));

    button->SetOnClicked([this, index]() {
        ToggleMenu(index);
        return Reply::Handled();
    });
    button->SetOnHovered([this, index]() {
        if (HasOpenMenu())
            OpenMenu(index);
    });

    menus.push_back({.anchor = anchor, .button = button});
    menuPanel->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[anchor]);
    return this;
}

void EditorMenuBar::OpenMenu(size_t index)
{
    if (index >= menus.size())
        return;

    const int32 current = FindOpenMenuIndex();
    if (current == static_cast<int32>(index))
        return;
    if (current != INDEX_NONE)
        menus[current].anchor->Close();
    menus[index].anchor->Open();
}

void EditorMenuBar::ToggleMenu(size_t index)
{
    if (index >= menus.size())
        return;
    if (menus[index].anchor->IsOpen())
        menus[index].anchor->Close();
    else
        OpenMenu(index);
}

void EditorMenuBar::CloseMenu()
{
    const int32 current = FindOpenMenuIndex();
    if (current != INDEX_NONE)
        menus[current].anchor->Close();
}

bool EditorMenuBar::HasOpenMenu() const
{
    return FindOpenMenuIndex() != INDEX_NONE;
}

int32 EditorMenuBar::FindOpenMenuIndex() const
{
    for (size_t index = 0; index < menus.size(); ++index)
    {
        if (menus[index].anchor->IsOpen())
            return static_cast<int32>(index);
    }
    return INDEX_NONE;
}

}
