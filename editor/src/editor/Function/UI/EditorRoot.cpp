#include "editor/Function/UI/EditorRoot.h"
#include "editor/Function/UI/EditorMenuBar.h"
#include "editor/Function/UI/EditorTheme.h"
#include "editor/Function/UI/Docking/DockSpace.h"
#include "editor/Function/UI/Docking/DockTab.h"
#include "editor/Function/UI/Docking/DockTabStack.h"
#include "Function/UI/MenuItem.h"
#include "Function/UI/Panel.h"
#include "Function/UI/StyledBox.h"
#include "Function/UI/StyledText.h"
#include "Function/UI/UISystem.h"

namespace Zafkiel
{
namespace
{
const char *PanelName(EditorPanelType type)
{
    switch (type)
    {
    case EditorPanelType::Assets: return "文件";
    case EditorPanelType::SceneHierarchy: return "场景层级";
    case EditorPanelType::SceneView: return "场景视图";
    case EditorPanelType::GameView: return "游戏视图";
    case EditorPanelType::Inspector: return "检查器";
    }
    return "面板";
}

Ref<Widget> MakeMenu(const std::vector<std::pair<std::string, UIAction>> &actions)
{
    auto panel = CreateWidget<Panel>();
    panel->SetLayoutRule(LayoutRule::Vertical);
    for (const auto &[name, action] : actions)
    {
        auto item = CreateWidget<MenuItem>(action, MenuItem::SubMenuFactory{}, EditorStyleNames::MenuItem);
        item->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[CreateWidget<StyledText>(name,
            action.CanExecute() ? EditorStyleNames::MenuText : EditorStyleNames::MenuTextDisabled)]);
        panel->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[item]);
    }
    auto popup = CreateWidget<StyledBox>(EditorStyleNames::MenuPopup);
    popup->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[panel]);
    return popup;
}
}

void EditorRoot::Construct(EditorRootArgs inArgs)
{
    args = MoveTemp(inArgs);
    dockSpace = CreateWidget<DockSpace>();
    auto menu = CreateWidget<EditorMenuBar>();
    menu->AddMenu("文件", [this] {
        return MakeMenu({
            {"打开项目…", {.execute = [this] { Queue(args.openProject); }}},
            {"关闭项目", {.execute = [this] { Queue(args.closeProject); }, .canExecute = [this] { return projectOpen; }}},
            {"保存场景", {.execute = [this] { Queue(args.saveScene); }, .canExecute = [this] { return args.canSave && args.canSave(); }}},
            {"导出项目…", {.execute = [this] { Queue(args.exportProject); }, .canExecute = [this] { return projectOpen && args.exportProject && (!args.canExport || args.canExport()); }}},
            {"退出", {.execute = [this] { Queue(args.exit); }}},
        });
    });
    menu->AddMenu("窗口", [this] {
        std::vector<std::pair<std::string, UIAction>> actions;
        for (const auto type : {EditorPanelType::Assets, EditorPanelType::SceneHierarchy,
                                EditorPanelType::SceneView, EditorPanelType::GameView, EditorPanelType::Inspector})
            actions.push_back({PanelName(type), {.execute = [this, type] { Queue([this, type] { OpenPanel(type); }); },
                                                .canExecute = [this] { return projectOpen; }}});
        return MakeMenu(actions);
    });
    auto workspace = CreateWidget<StyledBox>(EditorStyleNames::Workspace);
    workspace->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[dockSpace]);
    statusText = CreateWidget<StyledText>("尚未打开项目", EditorStyleNames::Placeholder);
    auto status = CreateWidget<StyledBox>(EditorStyleNames::StatusBar);
    status->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[statusText]);
    auto layout = CreateWidget<Panel>();
    layout->SetLayoutRule(LayoutRule::Vertical);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[menu]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow)[workspace]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[status]);
    SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[layout]);
}

void EditorRoot::ProcessCommands()
{
    while (!commands.empty())
    {
        auto batch = std::exchange(commands, {});
        for (auto &command : batch) if (command) command();
    }
}

Ref<DockTabStack> EditorRoot::CreatePanelStack(EditorPanelType type)
{
    if (!projectOpen || !args.createPanel) return nullptr;
    const auto id = ++nextID;
    auto widget = args.createPanel(type, id);
    if (!widget) return nullptr;
    auto tab = CreateWidget<DockTab>(PanelName(type));
    tab->SetTabContent(widget);
    tab->SetOnClose([this, id] { Queue([this, id] { ClosePanel(id); }); });
    auto stack = CreateWidget<DockTabStack>();
    stack->OpenTab(tab);
    panels.push_back({id, type, widget, tab});
    return stack;
}

void EditorRoot::CreateDefaultLayout()
{
    // 左侧上下分屏，右侧三个属性列；复用正式停靠节点，分隔条仍可自由调整。
    auto views = CreateWidget<DockSplitter>(LayoutRule::Vertical);
    auto scene = CreatePanelStack(EditorPanelType::SceneView);
    auto game = CreatePanelStack(EditorPanelType::GameView);
    if (scene) views->AddChild(scene, 0.6f);
    if (game) views->AddChild(game, 0.4f);
    if (scene || game) dockSpace->AddChild(views, 0.52f);
    if (auto hierarchy = CreatePanelStack(EditorPanelType::SceneHierarchy)) dockSpace->AddChild(hierarchy, 0.14f);
    if (auto assets = CreatePanelStack(EditorPanelType::Assets)) dockSpace->AddChild(assets, 0.16f);
    if (auto inspector = CreatePanelStack(EditorPanelType::Inspector)) dockSpace->AddChild(inspector, 0.18f);
}

EditorPanelID EditorRoot::OpenPanel(EditorPanelType type)
{
    auto stack = CreatePanelStack(type);
    if (!stack) return 0;
    const auto id = panels.back().id;
    auto space = CreateWidget<DockSpace>();
    space->AddChild(stack);
    auto area = dockSpace->GetPaintGeometry();
    if (area.size.x < 1 || area.size.y < 1) area = {.size = vec2(1000, 700)};
    const vec2 preferred = type == EditorPanelType::SceneView || type == EditorPanelType::GameView
        ? vec2(900, 560) : vec2(360, 540);
    const vec2 size = glm::min(preferred, glm::max(vec2(1), area.size - vec2(24)));
    const vec2 offset = glm::min(vec2(12 + ((panels.size() - 1) % 8) * 24), glm::max(vec2(0), area.size - size));
    auto floating = CreateWidget<DockSubWindow>(area.position + offset, size);
    floating->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[space]);
    space->SetParentSubWindow(floating);
    dockSpace->AddSubWindow(floating);
    return id;
}

Ref<Widget> EditorRoot::GetPanel(EditorPanelID id) const
{
    const auto it = std::ranges::find(panels, id, &EditorPanelInstance::id);
    return it == panels.end() ? Ref<Widget>{} : it->widget;
}

void EditorRoot::ClosePanel(EditorPanelID id)
{
    const auto it = std::ranges::find(panels, id, &EditorPanelInstance::id);
    if (it == panels.end()) return;
    const auto entry = *it;
    if (UISystem::IsInitialized()) UISystem::Instance().ClearWidgetInteraction(entry.widget);
    if (args.panelClosing) args.panelClosing(entry.type, entry.widget);
    entry.tab->SetOnClose({});
    if (auto bar = entry.tab->GetParent()) bar->CloseTab(entry.tab);
    panels.erase(it);
    if (entry.type == EditorPanelType::GameView &&
        std::ranges::none_of(panels, [](const auto &p) { return p.type == EditorPanelType::GameView; }) && args.lastGameViewClosed)
        args.lastGameViewClosed();
}

void EditorRoot::CloseAllPanels()
{
    if (UISystem::IsInitialized()) UISystem::Instance().ResetPointerInteraction();
    while (!panels.empty()) ClosePanel(panels.back().id);
    dockSpace->Clear();
}

void EditorRoot::SetProjectOpen(bool value)
{
    if (projectOpen == value) return;
    if (!value) CloseAllPanels();
    projectOpen = value;
    if (value) CreateDefaultLayout();
}

void EditorRoot::SetStatus(const std::string &text) { statusText->SetText(text); }
}
