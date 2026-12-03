#include "editor/Function/UI/SceneHierarchyPanel.h"
#include "editor/Function/UI/AssetDragDropOperation.h"
#include "editor/Resource/EditorAssetManager.h"

#include "Function/Scene/Components.h"
#include "Function/Scene/World.h"
#include "Function/UI/Panel.h"
#include "Function/UI/SearchBox.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/StyledButton.h"
#include "Function/UI/StyledText.h"
#include "Function/UI/TreeView.h"
#include "Function/UI/WidgetGeometryList.h"
#include "editor/Function/UI/EditorTheme.h"
#include "Function/UI/MenuItem.h"
#include "Function/UI/StyledBox.h"
#include "Function/UI/UISystem.h"

namespace Zafkiel
{

namespace
{

std::string FoldAsciiCase(std::string value)
{
    for (char &character : value)
    {
        const unsigned char byte = static_cast<unsigned char>(character);
        if (byte < 0x80)
            character = static_cast<char>(std::tolower(byte));
    }
    return value;
}

class HierarchyExpanderIcon : public Widget
{
  public:
    explicit HierarchyExpanderIcon(bool expanded) : expanded(expanded) {}

    vec2 GetDesiredSize() const override { return vec2(12.0f); }

    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElementList,
                                WidgetGeometryList &, uint32 layerId) override
    {
        vec4 color(0.82f, 0.84f, 0.88f, 1.0f);
        if (Ref<Theme> theme = ResolveTheme())
            if (const auto *style = theme->FindStyle<EditorHierarchyStyle>("Editor.Hierarchy"))
                color = style->expanderColor;

        constexpr float pixelSize = 2.0f;
        const vec2 origin = geometry.position + glm::max((geometry.size - vec2(10.0f)) * 0.5f, vec2(0.0f));
        const vec2 collapsedPoints[] = {
            {2.0f, 0.0f}, {4.0f, 2.0f}, {6.0f, 4.0f}, {4.0f, 6.0f}, {2.0f, 8.0f},
        };
        const vec2 expandedPoints[] = {
            {0.0f, 2.0f}, {2.0f, 4.0f}, {4.0f, 6.0f}, {6.0f, 4.0f}, {8.0f, 2.0f},
        };
        const vec2 *points = expanded ? expandedPoints : collapsedPoints;
        for (uint32 index = 0; index < 5; ++index)
            drawElementList.AddQuad(layerId, origin + points[index],
                                    origin + points[index] + vec2(pixelSize), color);
        return layerId;
    }

  private:
    bool expanded;
};

class ModelDropRow : public TableRow
{
  public:
    void Construct(std::function<Reply(DragDropEvent &, bool)> handler)
    {
        onDrag = MoveTemp(handler);
        TableRow::Construct(EditorStyleNames::HierarchyRow, EditorStyleNames::HierarchyRowSelected);
    }
    Reply OnDragOver(WidgetGeometry geometry, DragDropEvent &event) override
    {
        auto reply = onDrag(event, false);
        if (reply.IsHandled()) StyledButton::OnMouseEnter(geometry, event);
        else StyledButton::OnMouseLeave(geometry, event);
        return reply;
    }
    Reply OnDragLeave(WidgetGeometry geometry, DragDropEvent &event) override
    {
        return StyledButton::OnMouseLeave(geometry, event);
    }
    Reply OnDrop(WidgetGeometry geometry, DragDropEvent &event) override
    {
        StyledButton::OnMouseLeave(geometry, event);
        return onDrag(event, true);
    }

  private:
    std::function<Reply(DragDropEvent &, bool)> onDrag;
};

}

void SceneHierarchyPanel::Construct(World *inWorld)
{
    searchBox = CreateWidget<SearchBox>("", EditorStyleNames::HierarchySearchBox);
    searchBox->SetOnSearchTextChanged([this](const std::string &query) {
        const std::string foldedQuery = FoldAsciiCase(query);
        if (foldedQuery.empty())
            treeView->SetItemFilter({});
        else
            treeView->SetItemFilter([foldedQuery](const Entity &entity) {
                if (!entity.HasComponent<TagComponent>())
                    return false;
                return FoldAsciiCase(entity.GetComponent<TagComponent>().name).contains(foldedQuery);
            });
    });

    treeView = CreateWidget<TreeView<Entity>>();
    treeView->SetRowStyles(EditorStyleNames::HierarchyRow, EditorStyleNames::HierarchyRowSelected);
    treeView->SetOnContextMenuRequested([this](const Entity &entity, vec2 position) {
        if (!world || !world->HasEntity(entity) || !UISystem::IsInitialized()) return;
        auto menu = BuildContextMenu(entity.GetUUID());
        auto window = UISystem::Instance().FindWindowForWidget(this);
        if (!window || !menu) return;
        contextMenu.Dismiss();
        contextMenu = UISystem::Instance().OpenPopup(window, {.owner = this, .content = menu,
            .anchorGeometry = {.position = position}, .placement = PopupPlacement::AtPosition,
            .focusPolicy = PopupFocusPolicy::FocusPopup});
    });
    treeView->SetRowFactory([this](const Entity &entity) {
        const UUID parent = entity.GetUUID();
        return CreateWidget<ModelDropRow>([this, parent](DragDropEvent &event, bool drop) {
            if (drop) return DropModel(event, parent);
            return CanDropModel(event, parent) ? Reply::Handled() : Reply::Unhandled();
        });
    });
    treeView->SetChildrenProvider([](const Entity &entity) {
        return entity.HasChildren() ? entity.GetChildren() : std::vector<Entity>{};
    });
    treeView->SetTreeRowContentFactory([this](const Entity &entity, const TreeRowInfo<Entity> &info) {
        return GenerateEntityRow(entity, info.depth, info.hasChildren, info.isExpanded);
    });
    auto layout = CreateWidget<Panel>();
    layout->SetLayoutRule(LayoutRule::Vertical)
        ->SetPadding({.left = 6.0f, .right = 6.0f, .top = 6.0f, .bottom = 6.0f})
        ->SetSpace({.vertical = 6.0f})
        ->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[searchBox])
        ->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow)[treeView]);
    SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[layout]);
    SetWorld(inWorld);
}

SceneHierarchyPanel *SceneHierarchyPanel::SetWorld(World *inWorld)
{
    contextMenu.Dismiss();
    world = inWorld;
    treeView->GetSelectionModel().Clear();
    Refresh();
    return this;
}

void SceneHierarchyPanel::Refresh()
{
    contextMenu.Dismiss();
    treeView->SetRootItems(GetRootEntities());
}

void SceneHierarchyPanel::SelectEntity(Entity entity)
{
    if (!world || !world->HasEntity(entity))
    {
        ClearSelection();
        return;
    }

    std::vector<Entity> ancestors;
    for (Entity cursor = entity; cursor.HasParent(); cursor = cursor.GetParent())
        ancestors.push_back(cursor.GetParent());
    for (auto it = ancestors.rbegin(); it != ancestors.rend(); ++it)
        treeView->SetItemExpanded(*it, true);
    treeView->SelectItem(entity);
}

void SceneHierarchyPanel::ClearSelection()
{
    treeView->GetSelectionModel().Clear();
}

void SceneHierarchyPanel::SetOnSelectionChanged(SelectionChanged callback)
{
    treeView->SetOnSelectionChanged(MoveTemp(callback));
}

void SceneHierarchyPanel::SetOnModelDropped(std::function<void(AssetHandle, UUID)> callback)
{
    onModelDropped = MoveTemp(callback);
}

Ref<Widget> SceneHierarchyPanel::BuildContextMenu(UUID entity)
{
    if (!world || !world->HasEntity(entity) || !modelDropEnabled || !onDeleteEntity) return nullptr;
    auto items = CreateWidget<Panel>();
    items->SetLayoutRule(LayoutRule::Vertical);
    auto add = [&](const char *label, std::function<void()> action) {
        auto item = CreateWidget<MenuItem>(UIAction{.execute = MoveTemp(action)},
            MenuItem::SubMenuFactory{}, EditorStyleNames::MenuItem);
        item->SetContent(SingleWidgetSlot()[CreateWidget<StyledText>(label, EditorStyleNames::MenuText)]);
        items->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[item]);
    };
    if (onFocusEntity) add("聚焦节点 (F)", [this, entity] { onFocusEntity(entity); });
    add("删除节点及子节点", [this, entity] { onDeleteEntity(entity); });
    auto menu = CreateWidget<StyledBox>(EditorStyleNames::MenuPopup);
    menu->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[items]);
    return menu;
}

Reply SceneHierarchyPanel::OnKeyDown(WidgetGeometry geometry, KeyEvent &event)
{
    const auto &selected = treeView->GetSelectionModel().GetSelectedItems();
    if (event.GetKeyCode() == KeyCode::F && world && !selected.empty() &&
        world->HasEntity(selected.front()) && onFocusEntity)
    {
        onFocusEntity(selected.front().GetUUID());
        return Reply::Handled();
    }
    return CompoundWidget::OnKeyDown(geometry, event);
}

uint32 SceneHierarchyPanel::GenerateDrawElements(WidgetGeometry geometry, DrawElementList &draw,
                                                WidgetGeometryList &widgets, uint32 layer)
{
    // 空白区也参与命中测试，空场景没有任何行时仍能接受模型。
    widgets.AddWidgetGeometry(this, geometry, draw.GetCurrentClipState().rect, layer);
    return CompoundWidget::GenerateDrawElements(geometry, draw, widgets, layer);
}

bool SceneHierarchyPanel::CanDropModel(const DragDropEvent &event, UUID parent) const
{
    if (!world || !modelDropEnabled || !onModelDropped || !event.GetOperation().Is<AssetDragDropOperation>() ||
        (parent != UUID{0} && !world->HasEntity(parent))) return false;
    const auto operation = event.GetOperation().As<AssetDragDropOperation>();
    auto &assets = EditorAssetManager::Instance();
    if (operation->GetAssetRoot() != assets.GetAssetDirectory() || !assets.IsAssetValid(operation->GetHandle())) return false;
    return assets.GetAssetMetadata(operation->GetHandle())->type == AssetType::Model;
}

Reply SceneHierarchyPanel::DropModel(DragDropEvent &event, UUID parent)
{
    if (!CanDropModel(event, parent)) return Reply::Unhandled();
    // 回调只排队，不在拖放事件栈内重建树或创建实体。
    onModelDropped(event.GetOperation().As<AssetDragDropOperation>()->GetHandle(), parent);
    return Reply::Handled();
}

Reply SceneHierarchyPanel::OnDragOver(WidgetGeometry, DragDropEvent &event)
{
    return CanDropModel(event, UUID{0}) ? Reply::Handled() : Reply::Unhandled();
}

Reply SceneHierarchyPanel::OnDrop(WidgetGeometry, DragDropEvent &event)
{
    return DropModel(event, UUID{0});
}

std::vector<Entity> SceneHierarchyPanel::GetRootEntities() const
{
    if (!world)
        return {};
    std::vector<Entity> roots;
    for (Entity entity : world->AllEntities())
        if (!entity.HasParent())
            roots.push_back(entity);
    return roots;
}

Ref<Widget> SceneHierarchyPanel::GenerateEntityRow(
    const Entity &entity, uint32 depth, bool hasChildren, bool expanded)
{
    auto rowContent = CreateWidget<Panel>();
    rowContent->SetLayoutRule(LayoutRule::Horizontal);
    rowContent->SetPadding({.left = static_cast<float>(depth) * 16.0f});

    if (hasChildren)
    {
        auto arrow = CreateWidget<StyledButton>(
            ButtonClickMethod::DownAndUp, nullptr, EditorStyleNames::HierarchyExpander);
        arrow->SetContent(SingleWidgetSlot()
            .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Center)
            .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)
            [CreateRef<HierarchyExpanderIcon>(expanded)]);
        arrow->SetOnClicked([tree = treeView.get(), entity]() {
            tree->ToggleItemExpansion(entity);
            return Reply::Handled();
        });
        rowContent->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[arrow]);
    }
    else
    {
        auto spacer = CreateWidget<Panel>();
        spacer->SetSize(vec2(18.0f, 1.0f));
        rowContent->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[spacer]);
    }

    std::string name = "Entity";
    if (entity.HasComponent<TagComponent>())
        name = entity.GetComponent<TagComponent>().name;
    rowContent->AddChild(Panel::Slot()
        .SetSizeRule(SizeRule::Grow)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)
        [CreateWidget<StyledText>(MoveTemp(name), EditorStyleNames::HierarchyText)]);
    return rowContent;
}

}
