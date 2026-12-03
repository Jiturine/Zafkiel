#pragma once

#include "Function/UI/ListView.h"

namespace Zafkiel
{

template <typename ItemType>
struct TreeRowInfo
{
    uint32 depth = 0;
    bool hasChildren = false;
    bool isExpanded = false;
};

template <typename ItemType>
class TreeView : public ListView<ItemType>
{
  public:
    using ChildrenProvider = std::function<std::vector<ItemType>(const ItemType &)>;
    using TreeRowContentFactory = std::function<Ref<Widget>(const ItemType &, const TreeRowInfo<ItemType> &)>;
    using ItemFilter = std::function<bool(const ItemType &)>;

    void Construct()
    {
        ListView<ItemType>::Construct();
    }

    TreeView *SetRootItems(std::vector<ItemType> roots)
    {
        rootItems = MoveTemp(roots);
        rootItemsProvider = {};
        RequestTreeRefresh();
        return this;
    }

    TreeView *SetRootItemsProvider(typename ListView<ItemType>::ItemsProvider provider)
    {
        rootItemsProvider = MoveTemp(provider);
        RequestTreeRefresh();
        return this;
    }

    TreeView *SetChildrenProvider(ChildrenProvider provider)
    {
        childrenProvider = MoveTemp(provider);
        RequestTreeRefresh();
        return this;
    }

    TreeView *SetTreeRowContentFactory(TreeRowContentFactory factory)
    {
        treeRowContentFactory = MoveTemp(factory);
        RequestTreeRefresh();
        return this;
    }

    TreeView *SetItemFilter(ItemFilter filter)
    {
        itemFilter = MoveTemp(filter);
        RequestTreeRefresh();
        return this;
    }

    void RequestTreeRefresh()
    {
        flattenedInfo.clear();
        std::vector<ItemType> flattened;
        const std::vector<ItemType> roots = rootItemsProvider ? rootItemsProvider() : rootItems;
        for (const ItemType &root : roots)
        {
            if (itemFilter)
                AppendFiltered(root, 0, flattened, flattenedInfo);
            else
                AppendVisible(root, 0, flattened);
        }
        ListView<ItemType>::SetItems(MoveTemp(flattened));
    }

    bool IsItemExpanded(const ItemType &item) const
    {
        return std::find(expandedItems.begin(), expandedItems.end(), item) != expandedItems.end();
    }

    void SetItemExpanded(const ItemType &item, bool expanded)
    {
        auto it = std::find(expandedItems.begin(), expandedItems.end(), item);
        if (expanded && it == expandedItems.end())
            expandedItems.push_back(item);
        else if (!expanded && it != expandedItems.end())
            expandedItems.erase(it);
        else return;
        RequestTreeRefresh();
    }

    void ToggleItemExpansion(const ItemType &item) { SetItemExpanded(item, !IsItemExpanded(item)); }

    Reply OnKeyDown(WidgetGeometry geometry, KeyEvent &event) override
    {
        const auto &selected = this->selection.GetSelectedItems();
        if (!selected.empty())
        {
            const ItemType item = selected.front();
            if (event.GetKeyCode() == KeyCode::Right)
            {
                if (HasChildren(item) && !IsItemExpanded(item))
                    SetItemExpanded(item, true);
                else
                {
                    auto children = GetChildren(item);
                    if (!children.empty()) this->SelectItem(children.front());
                }
                return Reply::Handled();
            }
            if (event.GetKeyCode() == KeyCode::Left)
            {
                if (IsItemExpanded(item))
                    SetItemExpanded(item, false);
                else if (const ItemType *parent = FindVisibleParent(item))
                    this->SelectItem(*parent);
                return Reply::Handled();
            }
        }
        return ListView<ItemType>::OnKeyDown(geometry, event);
    }

    const std::vector<TreeRowInfo<ItemType>> &GetVisibleRowInfo() const { return flattenedInfo; }

  protected:
    Ref<Widget> GenerateRowContent(const ItemType &item, size_t index) override
    {
        if (!treeRowContentFactory || index >= flattenedInfo.size())
            return nullptr;
        return treeRowContentFactory(item, flattenedInfo[index]);
    }

  private:
    std::vector<ItemType> GetChildren(const ItemType &item) const
    {
        return childrenProvider ? childrenProvider(item) : std::vector<ItemType>{};
    }

    bool HasChildren(const ItemType &item) const { return !GetChildren(item).empty(); }

    void AppendVisible(const ItemType &item, uint32 depth, std::vector<ItemType> &flattened)
    {
        std::vector<ItemType> children = GetChildren(item);
        const bool expanded = IsItemExpanded(item);
        flattened.push_back(item);
        flattenedInfo.push_back({depth, !children.empty(), expanded});
        if (expanded)
            for (const ItemType &child : children)
                AppendVisible(child, depth + 1, flattened);
    }

    bool AppendFiltered(const ItemType &item, uint32 depth, std::vector<ItemType> &flattened,
                        std::vector<TreeRowInfo<ItemType>> &rowInfo)
    {
        std::vector<ItemType> matchingDescendants;
        std::vector<TreeRowInfo<ItemType>> descendantInfo;
        const std::vector<ItemType> children = GetChildren(item);
        for (const ItemType &child : children)
            AppendFiltered(child, depth + 1, matchingDescendants, descendantInfo);

        const bool matches = itemFilter(item);
        if (!matches && matchingDescendants.empty())
            return false;

        flattened.push_back(item);
        rowInfo.push_back({depth, !matchingDescendants.empty(), !matchingDescendants.empty()});
        flattened.insert(flattened.end(), matchingDescendants.begin(), matchingDescendants.end());
        rowInfo.insert(rowInfo.end(), descendantInfo.begin(), descendantInfo.end());
        return true;
    }

    const ItemType *FindVisibleParent(const ItemType &item) const
    {
        auto it = std::find(this->visibleItems.begin(), this->visibleItems.end(), item);
        if (it == this->visibleItems.end()) return nullptr;
        const size_t index = std::distance(this->visibleItems.begin(), it);
        if (index == 0 || flattenedInfo[index].depth == 0) return nullptr;
        const uint32 parentDepth = flattenedInfo[index].depth - 1;
        for (size_t cursor = index; cursor-- > 0;)
            if (flattenedInfo[cursor].depth == parentDepth)
                return &this->visibleItems[cursor];
        return nullptr;
    }

    std::vector<ItemType> rootItems;
    typename ListView<ItemType>::ItemsProvider rootItemsProvider;
    ChildrenProvider childrenProvider;
    TreeRowContentFactory treeRowContentFactory;
    ItemFilter itemFilter;
    std::vector<ItemType> expandedItems;
    std::vector<TreeRowInfo<ItemType>> flattenedInfo;
};

}
