#include "editor/Function/UI/AssetBrowserPanel.h"
#include "editor/Function/UI/AssetDragDropOperation.h"
#include "editor/Function/UI/EditorTheme.h"
#include "editor/Resource/EditorAssetManager.h"
#include "Function/UI/StyledButton.h"
#include "Function/UI/StyledText.h"
#include "Function/UI/MenuItem.h"
#include "Function/UI/StyledBox.h"
#include "Function/UI/UISystem.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/WidgetGeometryList.h"

namespace Zafkiel
{
namespace
{
class ModelAssetRow : public TableRow
{
  public:
    void Construct(AssetHandle inHandle, Path inRoot)
    {
        handle = inHandle;
        root = MoveTemp(inRoot);
        TableRow::Construct(EditorStyleNames::AssetRow, EditorStyleNames::AssetRowSelected);
    }

    Reply OnMouseButtonDown(WidgetGeometry geometry, PointerEvent &event) override
    {
        auto reply = TableRow::OnMouseButtonDown(geometry, event);
        if (event.GetEffectingButton() == MouseButton::Left && IsEnabled())
            reply.DetectDrag(this, MouseButton::Left);
        return reply;
    }

    Reply OnDragDetected(WidgetGeometry, PointerEvent &, vec2) override
    {
        // 开始拖放后必须解除按钮的鼠标捕获，后续事件才会路由到目标层级节点。
        return Reply::Handled().ReleaseMouseCapture().BeginDragDrop(
            CreateRef<AssetDragDropOperation>(handle, root));
    }

  private:
    AssetHandle handle{0};
    Path root;
};
}

void AssetBrowserPanel::Construct(Path inRoot, std::function<void(AssetHandle)> onOpenScene, Dispatcher dispatcher,
                                 std::function<void(Path, ShaderFamily)> onImport, std::function<void(AssetHandle)> onSetStart,
                                 std::function<void(Path)> onCreateScene)
{
    root = MoveTemp(inRoot);
    openScene = MoveTemp(onOpenScene);
    dispatch = MoveTemp(dispatcher);
    importModel = MoveTemp(onImport);
    setStartScene = MoveTemp(onSetStart);
    createScene = MoveTemp(onCreateScene);
    list = CreateWidget<ListView<AssetBrowserEntry>>();
    list->SetRowStyles(EditorStyleNames::AssetRow, EditorStyleNames::AssetRowSelected);
    list->SetRowFactory([this](const AssetBrowserEntry &entry) -> Ref<TableRow> {
        if (!entry.directory)
        {
            const auto metadata = EditorAssetManager::Instance().GetAssetMetadata(entry.handle);
            if (metadata && metadata->type == AssetType::Model)
                return CreateWidget<ModelAssetRow>(entry.handle, root);
        }
        return CreateWidget<TableRow>(EditorStyleNames::AssetRow, EditorStyleNames::AssetRowSelected);
    });
    list->SetRowContentFactory([](const AssetBrowserEntry &entry) -> Ref<Widget> {
        return CreateWidget<StyledText>(entry.name + (entry.directory ? "/" : ""), EditorStyleNames::PanelText);
    });
    list->SetOnItemActivated([this](const AssetBrowserEntry &entry) {
        const auto copy = entry;
        auto action = [this, copy] { Activate(copy); };
        if (dispatch) dispatch(MoveTemp(action)); else action();
    });
    list->SetOnContextMenuRequested([this](const AssetBrowserEntry &entry, vec2 position) { ShowContextMenu(position, entry); });
    auto makeButton = [this](const char *label, std::function<void()> action) {
        auto button = CreateWidget<StyledButton>(ButtonClickMethod::DownAndUp, nullptr, EditorStyleNames::ToolbarButton);
        button->SetContent(SingleWidgetSlot()[CreateWidget<StyledText>(label, EditorStyleNames::PanelText)]);
        button->SetOnClicked([this, action = MoveTemp(action)] {
            if (dispatch) dispatch(action); else action();
            return Reply::Handled();
        });
        return button;
    };
    upButton = makeButton("上一级", [this] { GoUp(); });
    auto toolbar = CreateWidget<Panel>();
    toolbar->SetLayoutRule(LayoutRule::Horizontal)->SetSpace({.horizontal = 6});
    toolbar->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[upButton]);
    toolbar->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[makeButton("刷新", [this] { Refresh(); })]);
    pathText = CreateWidget<StyledText>("/", EditorStyleNames::Placeholder);
    auto layout = CreateWidget<Panel>();
    layout->SetLayoutRule(LayoutRule::Vertical)->SetPadding({.left = 6, .right = 6, .top = 6, .bottom = 6})
        ->SetSpace({.vertical = 6});
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[toolbar]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[pathText]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow)[list]);
    SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[layout]);
    Navigate({});
}

bool AssetBrowserPanel::Navigate(const Path &relative)
{
    std::error_code error;
    const auto canonicalRoot = std::filesystem::weakly_canonical(root, error);
    if (error) return false;
    const auto destination = std::filesystem::weakly_canonical(canonicalRoot / relative, error);
    const auto normalized = destination.lexically_relative(canonicalRoot);
    if (error || normalized.empty() || *normalized.begin() == ".." ||
        !std::filesystem::is_directory(destination, error) || error) return false;
    root = canonicalRoot;
    directory = normalized == "." ? Path{} : normalized;
    list->GetScrollView()->SetScrollOffset(0);
    list->GetSelectionModel().Clear();
    Refresh();
    return true;
}

void AssetBrowserPanel::GoUp()
{
    if (!directory.empty()) Navigate(directory.parent_path());
}

void AssetBrowserPanel::Refresh()
{
    contextMenu.Dismiss();
    if (UISystem::IsInitialized()) UISystem::Instance().ClearWidgetInteraction(list);
    std::vector<AssetBrowserEntry> entries;
    std::error_code error;
    for (std::filesystem::directory_iterator it(root / directory, error), end; !error && it != end; it.increment(error))
    {
        const auto canonical = std::filesystem::weakly_canonical(it->path(), error);
        if (error) break;
        const auto path = canonical.lexically_relative(root);
        if (path.empty() || *path.begin() == "..") continue;
        const bool folder = it->is_directory(error);
        if (error) break;
        AssetHandle handle{0};
        if (!folder)
        {
            if (!it->is_regular_file(error) || it->path().extension() == ".meta") continue;
            handle = EditorAssetManager::Instance().GetRegisteredAsset(path);
            if (static_cast<uint64>(handle) == 0) continue;
        }
        entries.push_back({path, it->path().filename().string(), folder, handle});
    }
    std::ranges::sort(entries, [](const auto &a, const auto &b) {
        if (a.directory != b.directory) return a.directory;
        return a.name < b.name;
    });
    list->SetItems(MoveTemp(entries));
    pathText->SetText(error ? "无法读取目录" : "/" + directory.generic_string());
    upButton->SetEnabled(!directory.empty());
}

void AssetBrowserPanel::Activate(const AssetBrowserEntry &entry)
{
    if (entry.directory) { Navigate(entry.path); return; }
    const auto metadata = EditorAssetManager::Instance().GetAssetMetadata(entry.handle);
    if (metadata && metadata->type == AssetType::Scene && openScene) openScene(entry.handle);
}

uint32 AssetBrowserPanel::GenerateDrawElements(WidgetGeometry geometry, DrawElementList &draw, WidgetGeometryList &widgets, uint32 layer)
{
    widgets.AddWidgetGeometry(this, geometry, draw.GetCurrentClipState().rect, layer);
    return CompoundWidget::GenerateDrawElements(geometry, draw, widgets, layer);
}

Reply AssetBrowserPanel::OnMouseButtonDown(WidgetGeometry, PointerEvent &event)
{
    if (event.GetEffectingButton() != MouseButton::Right) return Reply::Unhandled();
    ShowContextMenu(event.GetPosition());
    return Reply::Handled();
}

Ref<Widget> AssetBrowserPanel::BuildContextMenu(std::optional<AssetBrowserEntry> entry)
{
    auto items = CreateWidget<Panel>();
    items->SetLayoutRule(LayoutRule::Vertical);
    auto add = [&](const std::string &label, std::function<void()> action) {
        auto item = CreateWidget<MenuItem>(UIAction{.execute = [this, action = MoveTemp(action)] {
            if (dispatch) dispatch(action); else action();
        }}, MenuItem::SubMenuFactory{}, EditorStyleNames::MenuItem);
        item->SetContent(SingleWidgetSlot()[CreateWidget<StyledText>(label, EditorStyleNames::MenuText)]);
        items->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[item]);
    };
    if (!entry || entry->directory)
    {
        const auto folder = entry ? entry->path : directory;
        if (!importModel && !createScene) return nullptr;
        if (createScene) add("新建场景", [this, folder] { createScene(folder); });
        // PBR 是默认操作，其余两项与原来的命令行导入选项对应。
        if (importModel) for (const auto &[label, family] : std::initializer_list<std::pair<const char *, ShaderFamily>>{
                 {"导入模型…（PBR）", ShaderFamily::PBR}, {"导入模型…（Blinn-Phong）", ShaderFamily::BlinnPhong},
                 {"导入模型…（Unlit）", ShaderFamily::Unlit}})
            add(label, [this, folder, family] { importModel(folder, family); });
    }
    else
    {
        const auto metadata = EditorAssetManager::Instance().GetAssetMetadata(entry->handle);
        if (!metadata || metadata->type != AssetType::Scene || !setStartScene) return nullptr;
        add("设为启动场景", [this, handle = entry->handle] { setStartScene(handle); });
    }
    auto menu = CreateWidget<StyledBox>(EditorStyleNames::MenuPopup);
    menu->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[items]);
    return menu;
}

void AssetBrowserPanel::ShowContextMenu(vec2 position, std::optional<AssetBrowserEntry> entry)
{
    if (!UISystem::IsInitialized()) return;
    auto window = UISystem::Instance().FindWindowForWidget(this);
    auto menu = BuildContextMenu(MoveTemp(entry));
    if (!window || !menu) return;
    contextMenu.Dismiss();
    contextMenu = UISystem::Instance().OpenPopup(window, {.owner = this, .content = menu,
        .anchorGeometry = {.position = position}, .placement = PopupPlacement::AtPosition,
        .focusPolicy = PopupFocusPolicy::FocusPopup});
}
}
