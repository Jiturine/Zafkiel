#pragma once

#include "Function/Scene/Entity.h"
#include "Function/UI/CompoundWidget.h"
#include "Function/UI/SearchBox.h"
#include "Function/UI/TreeView.h"
#include "Resource/Asset.h"
#include "Function/UI/Popup.h"

namespace Zafkiel
{

class World;
class SceneHierarchyPanel : public CompoundWidget
{
  public:
    using SelectionChanged = std::function<void(const std::vector<Entity> &)>;

    void Construct(World *world = nullptr);

    SceneHierarchyPanel *SetWorld(World *world);
    void Refresh();
    void SelectEntity(Entity entity);
    void ClearSelection();
    void SetOnSelectionChanged(SelectionChanged callback);
    void SetOnModelDropped(std::function<void(AssetHandle, UUID)> callback);
    void SetModelDropEnabled(bool enabled) { modelDropEnabled = enabled; }
    void SetOnDeleteEntity(std::function<void(UUID)> callback) { onDeleteEntity = MoveTemp(callback); }
    void SetOnFocusEntity(std::function<void(UUID)> callback) { onFocusEntity = MoveTemp(callback); }
    Reply OnKeyDown(WidgetGeometry geometry, KeyEvent &event) override;
    Ref<Widget> BuildContextMenu(UUID entity);
    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &draw, WidgetGeometryList &widgets, uint32 layer) override;
    Reply OnDragOver(WidgetGeometry geometry, DragDropEvent &event) override;
    Reply OnDrop(WidgetGeometry geometry, DragDropEvent &event) override;

    Ref<TreeView<Entity>> GetTreeView() const { return treeView; }
    Ref<SearchBox> GetSearchBox() const { return searchBox; }

  private:
    std::vector<Entity> GetRootEntities() const;
    Ref<Widget> GenerateEntityRow(const Entity &entity, uint32 depth, bool hasChildren, bool expanded);
    bool CanDropModel(const DragDropEvent &event, UUID parent) const;
    Reply DropModel(DragDropEvent &event, UUID parent);

    World *world = nullptr;
    Ref<TreeView<Entity>> treeView;
    Ref<SearchBox> searchBox;
    std::function<void(AssetHandle, UUID)> onModelDropped;
    bool modelDropEnabled = true;
    std::function<void(UUID)> onDeleteEntity;
    std::function<void(UUID)> onFocusEntity;
    PopupHandle contextMenu;
};

}
