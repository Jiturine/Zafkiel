#pragma once
#include "editor/Function/UI/Docking/DockTab.h"

namespace Zafkiel
{
class DockTabStack;

class DockTabBar : public Widget
{
  public:
    DockTabBar() { clipping = WidgetClipping::ClipToBounds; }

    virtual uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) override;

    virtual void ArrangeChildren(WidgetGeometry allocatedGeometry, std::vector<ArrangedWidget> &arrangedChildren) const override;

    virtual vec2 GetDesiredSize() const override;

    virtual Reply OnDragEnter(WidgetGeometry widgetGeometry, DragDropEvent &event) override;

    virtual Reply OnDragOver(WidgetGeometry widgetGeometry, DragDropEvent &event) override;

    virtual Reply OnDragLeave(WidgetGeometry widgetGeometry, DragDropEvent &event) override;

    virtual Reply OnDrop(WidgetGeometry widgetGeometry, DragDropEvent &event) override;

    Reply StartDraggingTab(Ref<DockTab> tabBeingDragged, vec2 tabGrabOffsetFraction, PointerEvent &pointerEvent);

    DockTabBar *SetParentStack(const Ref<DockTabStack> &stack)
    {
        parentTabStack = stack;
        return this;
    }

    Ref<DockTabStack> GetParentStack() const;

    void BringTabToFront(uint32 index)
    {
        if (index >= tabs.size())
            return;

        foregroundTabIndex = index;
        for (size_t tabIndex = 0; tabIndex < tabs.size(); ++tabIndex)
            tabs[tabIndex]->SetActive(tabIndex == index);
        RefreshParentContent();
    }

    void BringTabToFront(const Ref<DockTab> &tab)
    {
        auto it = std::find(tabs.begin(), tabs.end(), tab);
        if (it != tabs.end())
            BringTabToFront(static_cast<uint32>(it - tabs.begin()));
    }

    uint32 GetTabCount() const { return tabs.size(); }

    void AddTab(const Ref<DockTab> &tab)
    {
        tabs.push_back(tab);
        tab->SetParentTabBar(this);

        BringTabToFront(tab);
    }

    void RemoveTab(const Ref<DockTab> &tab)
    {
        auto it = std::find(tabs.begin(), tabs.end(), tab);
        if (it == tabs.end())
            return;

        uint32 removedIndex = static_cast<uint32>(it - tabs.begin());
        tabs.erase(it);
        tab->SetParentTabBar(nullptr);

        if (tabs.empty())
        {
            foregroundTabIndex = INDEX_NONE;
        }
        else if (foregroundTabIndex >= static_cast<int32>(tabs.size()))
        {
            foregroundTabIndex = static_cast<int32>(tabs.size() - 1);
        }
        else if (removedIndex < static_cast<uint32>(foregroundTabIndex))
        {
            --foregroundTabIndex;
        }
        if (foregroundTabIndex != INDEX_NONE)
        {
            for (size_t index = 0; index < tabs.size(); ++index)
                tabs[index]->SetActive(index == static_cast<size_t>(foregroundTabIndex));
            RefreshParentContent();
        }
    }

    void RefreshParentContent();
    void CloseTab(const Ref<DockTab> &tab);
    
  private:
    static constexpr int32 INDEX_NONE = -1;

    float ComputeDraggedTabOffset(WidgetGeometry allocatedGeometry, const PointerEvent& pointerEvent, vec2 tabGrabOffsetFraction) const;
    
    vec2 ComputeChildSize(vec2 allocatedSize) const;

    uint32 ComputeChildDropIndex(WidgetGeometry allocatedGeometry, Ref<DockTab> inDraggedTab) const;

    std::vector<Ref<DockTab>> tabs;

    Ref<DockTab> draggedTab;

    WeakRef<DockTabStack> parentTabStack;

    float draggedTabOffset;

    vec2 tabGrabOffsetFraction;

    int32 foregroundTabIndex = INDEX_NONE;
};

}
