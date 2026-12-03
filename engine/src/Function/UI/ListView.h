#pragma once

#include "Function/UI/CompoundWidget.h"
#include "Function/UI/Panel.h"
#include "Function/UI/ScrollView.h"
#include "Function/UI/SelectionModel.h"
#include "Function/UI/TableRow.h"

namespace Zafkiel
{

template <typename ItemType>
class ListView : public CompoundWidget
{
  public:
    using ItemsProvider = std::function<std::vector<ItemType>()>;
    using RowContentFactory = std::function<Ref<Widget>(const ItemType &)>;
    using RowFactory = std::function<Ref<TableRow>(const ItemType &)>;

    void Construct()
    {
        rowsPanel = CreateWidget<Panel>();
        rowsPanel->SetLayoutRule(LayoutRule::Vertical);
        scrollView = CreateWidget<ScrollView>();
        scrollView->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[rowsPanel]);
        SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[scrollView]);
        selection.SetOnSelectionChanged([this](const std::vector<ItemType> &selected) {
            UpdateRowSelection();
            if (onSelectionChanged)
                onSelectionChanged(selected);
        });
    }

    ListView *SetItems(std::vector<ItemType> inItems)
    {
        ownedItems = MoveTemp(inItems);
        itemsProvider = {};
        RequestRefresh();
        return this;
    }

    ListView *SetItemsProvider(ItemsProvider provider)
    {
        itemsProvider = MoveTemp(provider);
        RequestRefresh();
        return this;
    }

    ListView *SetRowContentFactory(RowContentFactory factory)
    {
        rowContentFactory = MoveTemp(factory);
        RequestRefresh();
        return this;
    }

    // 默认行负责选择；需要拖放等行为时可替换行控件，仍复用列表的选择和内容构建。
    ListView *SetRowFactory(RowFactory factory)
    {
        rowFactory = MoveTemp(factory);
        RequestRefresh();
        return this;
    }

    void RequestRefresh()
    {
        visibleItems = itemsProvider ? itemsProvider() : ownedItems;
        selection.RetainOnly(visibleItems);
        RebuildRows();
    }

    Reply OnKeyDown(WidgetGeometry, KeyEvent &event) override
    {
        if (visibleItems.empty())
            return Reply::Unhandled();

        int index = GetSelectedIndex();
        if (event.GetKeyCode() == KeyCode::Return && index >= 0 && onItemActivated)
        {
            onItemActivated(visibleItems[index]);
            return Reply::Handled();
        }
        switch (event.GetKeyCode())
        {
        case KeyCode::Up: index = index < 0 ? 0 : std::max(0, index - 1); break;
        case KeyCode::Down: index = index < 0 ? 0 : std::min(static_cast<int>(visibleItems.size()) - 1, index + 1); break;
        case KeyCode::Home: index = 0; break;
        case KeyCode::End: index = static_cast<int>(visibleItems.size()) - 1; break;
        default: return Reply::Unhandled();
        }
        SelectItem(visibleItems[index]);
        ScrollItemIntoView(static_cast<size_t>(index));
        return Reply::Handled();
    }

    void SelectItem(const ItemType &item)
    {
        selection.Select(item);
    }

    void SetOnSelectionChanged(typename SelectionModel<ItemType>::ChangedCallback callback)
    {
        onSelectionChanged = MoveTemp(callback);
    }
    void SetOnItemActivated(std::function<void(const ItemType &)> callback) { onItemActivated = MoveTemp(callback); }
    void SetOnContextMenuRequested(std::function<void(const ItemType &, vec2)> callback)
    {
        onContextMenuRequested = MoveTemp(callback);
        RequestRefresh();
    }

    void SetSelectionMode(SelectionMode mode) { selection.SetMode(mode); }

    SelectionModel<ItemType> &GetSelectionModel() { return selection; }
    const SelectionModel<ItemType> &GetSelectionModel() const { return selection; }
    const std::vector<ItemType> &GetVisibleItems() const { return visibleItems; }
    const std::vector<Ref<TableRow>> &GetRows() const { return rows; }
    Ref<ScrollView> GetScrollView() const { return scrollView; }

    ListView *SetRowStyles(std::string normal, std::string selected)
    {
        normalRowStyle = MoveTemp(normal);
        selectedRowStyle = MoveTemp(selected);
        RequestRefresh();
        return this;
    }

  protected:
    virtual Ref<Widget> GenerateRowContent(const ItemType &item, size_t)
    {
        return rowContentFactory ? rowContentFactory(item) : nullptr;
    }

    virtual void RebuildRows()
    {
        rows.clear();
        rowsPanel->children.clear();
        rows.reserve(visibleItems.size());
        for (size_t index = 0; index < visibleItems.size(); ++index)
        {
            auto row = rowFactory ? rowFactory(visibleItems[index])
                                  : CreateWidget<TableRow>(normalRowStyle, selectedRowStyle);
            row->SetSelected(selection.IsSelected(visibleItems[index]));
            row->SetOnSelectionRequested([this, index]() {
                if (index < visibleItems.size())
                    SelectItem(visibleItems[index]);
            });
            row->SetOnActivated([this, index]() {
                if (index < visibleItems.size() && onItemActivated) onItemActivated(visibleItems[index]);
            });
            if (onContextMenuRequested) row->SetOnContextMenuRequested([this, index](vec2 position) {
                if (index < visibleItems.size()) onContextMenuRequested(visibleItems[index], position);
            });
            if (Ref<Widget> rowContent = GenerateRowContent(visibleItems[index], index))
                row->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[rowContent]);
            rowsPanel->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[row]);
            rows.push_back(row);
        }
    }

    void UpdateRowSelection()
    {
        for (size_t index = 0; index < rows.size() && index < visibleItems.size(); ++index)
            rows[index]->SetSelected(selection.IsSelected(visibleItems[index]));
    }

    int GetSelectedIndex() const
    {
        const auto &selected = selection.GetSelectedItems();
        if (selected.empty())
            return -1;
        auto it = std::find(visibleItems.begin(), visibleItems.end(), selected.front());
        return it == visibleItems.end() ? -1 : static_cast<int>(std::distance(visibleItems.begin(), it));
    }

    void ScrollItemIntoView(size_t index)
    {
        if (index >= rows.size())
            return;
        const float viewportHeight = scrollView->GetPaintGeometry().size.y;
        if (viewportHeight <= 0.0f)
            return;

        float rowTop = 0.0f;
        for (size_t cursor = 0; cursor < index; ++cursor)
            rowTop += rows[cursor]->GetDesiredSize().y;
        const float rowBottom = rowTop + rows[index]->GetDesiredSize().y;
        const float currentOffset = scrollView->GetScrollOffset();
        if (rowTop < currentOffset)
            scrollView->SetScrollOffset(rowTop);
        else if (rowBottom > currentOffset + viewportHeight)
            scrollView->SetScrollOffset(rowBottom - viewportHeight);
    }

    std::vector<ItemType> ownedItems;
    std::vector<ItemType> visibleItems;
    ItemsProvider itemsProvider;
    RowContentFactory rowContentFactory;
    RowFactory rowFactory;
    SelectionModel<ItemType> selection;
    typename SelectionModel<ItemType>::ChangedCallback onSelectionChanged;
    std::function<void(const ItemType &)> onItemActivated;
    std::function<void(const ItemType &, vec2)> onContextMenuRequested;
    Ref<Panel> rowsPanel;
    Ref<ScrollView> scrollView;
    std::vector<Ref<TableRow>> rows;
    std::string normalRowStyle = "TableRow";
    std::string selectedRowStyle = "TableRow.Selected";
};

}
