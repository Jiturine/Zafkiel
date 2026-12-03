#pragma once

#include "Core/Base/Utils.h"

namespace Zafkiel
{

enum class SelectionMode
{
    Single,
    Multiple
};

template <typename ItemType>
class SelectionModel
{
  public:
    using ChangedCallback = std::function<void(const std::vector<ItemType> &)>;

    explicit SelectionModel(SelectionMode mode = SelectionMode::Single) : mode(mode) {}

    bool IsSelected(const ItemType &item) const
    {
        return std::find(selectedItems.begin(), selectedItems.end(), item) != selectedItems.end();
    }

    void Select(const ItemType &item)
    {
        if (mode == SelectionMode::Single)
        {
            if (selectedItems.size() == 1 && selectedItems.front() == item)
                return;
            selectedItems = {item};
        }
        else if (!IsSelected(item))
        {
            selectedItems.push_back(item);
        }
        else return;
        NotifyChanged();
    }

    void Toggle(const ItemType &item)
    {
        auto it = std::find(selectedItems.begin(), selectedItems.end(), item);
        if (it == selectedItems.end())
            Select(item);
        else
        {
            selectedItems.erase(it);
            NotifyChanged();
        }
    }

    void Clear()
    {
        if (selectedItems.empty())
            return;
        selectedItems.clear();
        NotifyChanged();
    }

    void RetainOnly(const std::vector<ItemType> &items)
    {
        const auto oldSize = selectedItems.size();
        std::erase_if(selectedItems, [&items](const ItemType &selected) {
            return std::find(items.begin(), items.end(), selected) == items.end();
        });
        if (oldSize != selectedItems.size())
            NotifyChanged();
    }

    void SetMode(SelectionMode inMode)
    {
        mode = inMode;
        if (mode == SelectionMode::Single && selectedItems.size() > 1)
        {
            selectedItems.erase(selectedItems.begin() + 1, selectedItems.end());
            NotifyChanged();
        }
    }

    SelectionMode GetMode() const { return mode; }
    const std::vector<ItemType> &GetSelectedItems() const { return selectedItems; }
    void SetOnSelectionChanged(ChangedCallback callback) { onSelectionChanged = MoveTemp(callback); }

  private:
    void NotifyChanged()
    {
        if (onSelectionChanged)
            onSelectionChanged(selectedItems);
    }

    SelectionMode mode;
    std::vector<ItemType> selectedItems;
    ChangedCallback onSelectionChanged;
};

}
