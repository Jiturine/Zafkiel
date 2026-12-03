#pragma once

#include "editor/Function/UI/Docking/DockSubWindow.h"
#include "Function/UI/SubWindow.h"
#include "editor/Function/UI/Docking/DockSplitter.h"

namespace Zafkiel
{

class DockSpace : public DockSplitter
{
  public:
    virtual uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) override;

    virtual Reply OnDragOver(WidgetGeometry widgetGeometry, DragDropEvent &event) override;

    virtual Reply OnDragLeave(WidgetGeometry widgetGeometry, DragDropEvent &event) override;

    virtual Reply OnDrop(WidgetGeometry widgetGeometry, DragDropEvent &event) override;
  
    virtual Ref<DockSpace> GetDockSpace() override { return this; }

    void CleanUp();

    void Construct() 
    {
        DockSplitter::Construct(LayoutRule::Horizontal);
    }

    void SetParentSubWindow(Ref<DockSubWindow> subWindow)
    {
        parentSubWindow = subWindow;
    }

    Ref<DockSubWindow> GetParentSubWindow() const
    {
        return parentSubWindow.Lock();
    }

    void AddSubWindow(const Ref<DockSubWindow> &subWindow)
    {
        subWindows.push_back(subWindow);
        subWindow->SetParentDockSpace(this);
    }

    const std::vector<Ref<DockSubWindow>> &GetSubWindows() const { return subWindows; }

    void RemoveSubWindow(const Ref<DockSubWindow> &subWindow)
    {
        std::erase(subWindows, subWindow);
    }

    void RaiseSubWindow(const Ref<DockSubWindow> &subWindow)
    {
        const auto it = std::find(subWindows.begin(), subWindows.end(), subWindow);
        if (it == subWindows.end()) return;
        subWindows.erase(it);
        subWindows.push_back(subWindow);
    }

    void Clear()
    {
        subWindows.clear();
        while (!children.empty()) RemoveChildAt(children.size() - 1);
        // 清理节点可能把根分隔器折叠成纵向；新项目重新从横向工作区开始。
        splitter->SetLayoutRule(LayoutRule::Horizontal);
        currentDockTargetDirection = DockTargetDirection::None;
    }

    virtual Type GetNodeType() const override { return Type::DockSpace; }
    
  private:
    DockTargetDirection ComputeDockTargetDirection(WidgetGeometry widgetGeometry, vec2 position);

    DockTargetDirection currentDockTargetDirection = DockTargetDirection::None;
  
    std::vector<Ref<DockSubWindow>> subWindows;

    WeakRef<DockSubWindow> parentSubWindow;
};

}
