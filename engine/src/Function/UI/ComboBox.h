#pragma once

#include "Function/UI/ComboButton.h"
#include "Function/UI/ListView.h"
#include "Function/UI/StyledBox.h"

namespace Zafkiel
{

template <typename ItemType>
class ComboBox : public ComboButton
{
  public:
    using OptionContentFactory = std::function<Ref<Widget>(const ItemType &)>;
    using SelectionChanged = std::function<void(const ItemType &)>;

    void Construct(std::string buttonStyle = "ComboButton",
                   std::string popupStyle = "ComboBox.Popup",
                   std::string rowStyle = "ComboBox.Row",
                   std::string selectedRowStyle = "ComboBox.Row.Selected")
    {
        this->popupStyle = MoveTemp(popupStyle);
        this->rowStyle = MoveTemp(rowStyle);
        this->selectedRowStyle = MoveTemp(selectedRowStyle);
        ComboButton::Construct(MoveTemp(buttonStyle), PopupPlacement::BelowAnchor,
                               PopupFocusPolicy::KeepCurrent);
        SetPopupContentFactory([this]() { return BuildPopupContent(); });
    }

    ComboBox *SetOptions(std::vector<ItemType> values)
    {
        options = MoveTemp(values);
        if (selectedItem && !ContainsOption(*selectedItem))
            selectedItem.reset();
        RebuildButtonContent();
        return this;
    }

    ComboBox *SetOptionContentFactory(OptionContentFactory factory)
    {
        optionContentFactory = MoveTemp(factory);
        return this;
    }

    ComboBox *SetSelectedContentFactory(OptionContentFactory factory)
    {
        selectedContentFactory = MoveTemp(factory);
        RebuildButtonContent();
        return this;
    }

    ComboBox *SetEmptyContent(Ref<Widget> content)
    {
        emptyContent = MoveTemp(content);
        RebuildButtonContent();
        return this;
    }

    ComboBox *SetSelectedItem(const ItemType &item, bool notify = false)
    {
        if (!ContainsOption(item))
            return this;
        const bool changed = !selectedItem || !(*selectedItem == item);
        selectedItem = item;
        RebuildButtonContent();
        if (changed && notify && onSelectionChanged)
            onSelectionChanged(*selectedItem);
        return this;
    }

    ComboBox *ClearSelection()
    {
        selectedItem.reset();
        RebuildButtonContent();
        return this;
    }

    ComboBox *SetOnSelectionChanged(SelectionChanged callback)
    {
        onSelectionChanged = MoveTemp(callback);
        return this;
    }

    const std::optional<ItemType> &GetSelectedItem() const { return selectedItem; }
    const std::vector<ItemType> &GetOptions() const { return options; }

    Reply OnKeyDown(WidgetGeometry geometry, KeyEvent &event) override
    {
        if (!IsOpen() && !options.empty()
            && (event.GetKeyCode() == KeyCode::Up || event.GetKeyCode() == KeyCode::Down))
        {
            auto iterator = selectedItem
                ? std::find(options.begin(), options.end(), *selectedItem)
                : options.end();
            size_t index = iterator == options.end()
                ? 0
                : static_cast<size_t>(std::distance(options.begin(), iterator));
            if (event.GetKeyCode() == KeyCode::Up)
                index = index == 0 ? options.size() - 1 : index - 1;
            else if (iterator != options.end())
                index = (index + 1) % options.size();
            SetSelectedItem(options[index], true);
            return Reply::Handled();
        }
        return ComboButton::OnKeyDown(geometry, event);
    }

  private:
    bool ContainsOption(const ItemType &item) const
    {
        return std::find(options.begin(), options.end(), item) != options.end();
    }

    void SelectFromPopup(const ItemType &item)
    {
        SetSelectedItem(item, true);
        Close();
    }

    void RebuildButtonContent()
    {
        Ref<Widget> content;
        if (selectedItem && selectedContentFactory)
            content = selectedContentFactory(*selectedItem);
        else
            content = emptyContent;
        SetButtonContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[content]);
    }

    Ref<Widget> BuildPopupContent()
    {
        auto list = CreateWidget<ListView<ItemType>>();
        list->SetRowStyles(rowStyle, selectedRowStyle);
        list->SetRowContentFactory([this](const ItemType &item) {
            return optionContentFactory ? optionContentFactory(item) : Ref<Widget>{};
        });
        list->SetItems(options);
        if (selectedItem)
            list->SelectItem(*selectedItem);
        list->SetOnSelectionChanged([this](const std::vector<ItemType> &selection) {
            if (!selection.empty())
                SelectFromPopup(selection.front());
        });

        auto popup = CreateWidget<StyledBox>(popupStyle);
        popup->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[list]);
        return popup;
    }

    std::vector<ItemType> options;
    std::optional<ItemType> selectedItem;
    OptionContentFactory optionContentFactory;
    OptionContentFactory selectedContentFactory;
    SelectionChanged onSelectionChanged;
    Ref<Widget> emptyContent;
    std::string popupStyle;
    std::string rowStyle;
    std::string selectedRowStyle;
};

}
