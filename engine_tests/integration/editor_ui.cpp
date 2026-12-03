#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "Function/Scene/World.h"
#include "Function/UI/Panel.h"
#include "Function/UI/StyledButton.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/Style.h"
#include "Function/UI/UISystem.h"
#include "editor/Function/UI/Docking/DockDragDropOperation.h"
#include "editor/Function/UI/Docking/DockSpace.h"
#include "editor/Function/UI/Docking/DockTabStack.h"
#include "editor/Function/UI/EditorMenuBar.h"
#include "editor/Function/UI/EditorRoot.h"
#include "editor/Function/UI/EditorTheme.h"
#include "editor/Function/UI/SceneHierarchyPanel.h"
#include "editor/Function/UI/SceneViewPanel.h"
#include "editor/Function/UI/GameViewPanel.h"
#include "editor/Function/UI/InspectorPanel.h"
#include "Function/UI/ExpandableArea.h"
#include "EngineReflGenerate.h"

using namespace Zafkiel;

namespace
{

std::vector<ArrangedWidget> Children(const Ref<Widget> &widget)
{
    std::vector<ArrangedWidget> children;
    widget->ArrangeChildren({.size = vec2(1280.0f, 720.0f)}, children);
    return children;
}

template <typename T>
std::vector<Ref<T>> FindWidgets(const Ref<Widget> &widget)
{
    std::vector<Ref<T>> found;
    if (widget.Is<T>()) found.push_back(widget.As<T>());
    for (const auto &child : Children(widget))
    {
        auto descendants = FindWidgets<T>(child.widget);
        found.insert(found.end(), descendants.begin(), descendants.end());
    }
    if (widget.Is<DockSpace>())
        for (const auto &window : widget.As<DockSpace>()->GetSubWindows())
        {
            auto descendants = FindWidgets<T>(window);
            found.insert(found.end(), descendants.begin(), descendants.end());
        }
    return found;
}

class ScopedUISystem
{
  public:
    ScopedUISystem() { UISystem::Init(); }
    ~ScopedUISystem() { UISystem::Destroy(); }
};

void Click(const Ref<Widget> &widget)
{
    const WidgetGeometry geometry{.size = vec2(100.0f, 30.0f)};
    WidgetPath path;
    path.Add({widget, geometry});
    PointerEvent down(vec2(10.0f), MouseButton::Left, {MouseButton::Left});
    UISystem::Instance().ProcessReply(widget->OnMouseButtonDown(geometry, down), path, &down);
    PointerEvent up(vec2(10.0f), MouseButton::Left, {});
    UISystem::Instance().ProcessReply(widget->OnMouseButtonUp(geometry, up), path, &up);
}

Ref<DockTabStack> MakeDockStack(const std::string &title, Ref<Widget> content = nullptr)
{
    auto stack = CreateWidget<DockTabStack>();
    auto tab = CreateWidget<DockTab>(title);
    tab->SetTabContent(content ? content : CreateWidget<Panel>());
    stack->OpenTab(tab);
    return stack;
}

Ref<Window> MakeDockWindow(const Ref<Widget> &content)
{
    auto window = CreateRef<Window>();
    window->SetSize(640, 360);
    window->SetTheme(EditorTheme::Create(nullptr));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[content]);
    return window;
}

void PaintWindow(const Ref<Window> &window)
{
    std::vector<DrawElementList> lists;
    window->DrawWindow(lists);
}

Reply RouteDockEvent(const WidgetPath &path, DragDropEvent &event, bool drop)
{
    for (const auto &arranged : path.widgets | std::views::reverse)
    {
        auto reply = drop ? arranged.widget->OnDrop(arranged.widgetGeometry, event)
                          : arranged.widget->OnDragOver(arranged.widgetGeometry, event);
        if (reply.IsHandled()) return reply;
    }
    return Reply::Unhandled();
}

}

TEST_CASE("EditorRoot starts empty and opens extra panels as floating instances", "[editor][panels]")
{
    int created = 0;
    auto root = CreateWidget<EditorRoot>(EditorRootArgs{
        .createPanel = [&](EditorPanelType, EditorPanelID) { ++created; return CreateWidget<Panel>(); },
    });
    const auto content = Children(root);
    REQUIRE(content.size() == 1);
    REQUIRE(content.front().widget.Is<Panel>());
    const auto layout = content.front().widget.As<Panel>();
    REQUIRE(layout->children.size() == 3);
    REQUIRE(layout->children[0].sizeRule == SizeRule::Auto);
    REQUIRE(layout->children[0].widget.Is<EditorMenuBar>());
    REQUIRE(layout->children[1].sizeRule == SizeRule::Grow);
    REQUIRE(FindWidgets<DockSpace>(root).size() == 1);
    REQUIRE(root->GetPanels().empty());
    REQUIRE(FindWidgets<DockTabStack>(root).empty());
    REQUIRE(root->OpenPanel(EditorPanelType::SceneView) == 0);
    REQUIRE(created == 0);
    root->SetProjectOpen(true);
    REQUIRE(created == 5);
    REQUIRE(root->GetPanels().size() == 5);
    REQUIRE(FindWidgets<DockSubWindow>(root).empty());
    const auto first = root->OpenPanel(EditorPanelType::SceneView);
    const auto second = root->OpenPanel(EditorPanelType::SceneView);
    REQUIRE(first != second);
    REQUIRE(created == 7);
    REQUIRE(root->GetPanels().size() == 7);
    REQUIRE(root->GetPanel(first) != root->GetPanel(second));
    REQUIRE(root->GetPanels()[5].tab->GetTabTitle() == "场景视图");
    REQUIRE(root->GetPanels()[6].tab->GetTabTitle() == "场景视图");
    REQUIRE(FindWidgets<DockSubWindow>(root).size() == 2);
    root->SetProjectOpen(false);
    REQUIRE(root->GetPanels().empty());
    REQUIRE(FindWidgets<DockSubWindow>(root).empty());
}

TEST_CASE("Opening a project builds the default dock layout once and restores it for the next project", "[editor][panels]")
{
    ScopedUISystem scopedSystem;
    auto root = CreateWidget<EditorRoot>(EditorRootArgs{
        .createPanel = [](EditorPanelType, EditorPanelID) { return CreateWidget<Panel>(); },
    });
    auto window = MakeDockWindow(root);
    EditorPanelID lastID = 0;
    for (int project = 0; project < 2; ++project)
    {
        root->SetProjectOpen(true);
        REQUIRE(root->GetPanels().size() == 5);
        REQUIRE(root->GetPanels().front().id > lastID);
        const auto entries = root->GetPanels();
        REQUIRE(entries[0].type == EditorPanelType::SceneView);
        REQUIRE(entries[1].type == EditorPanelType::GameView);
        REQUIRE(entries[2].type == EditorPanelType::SceneHierarchy);
        REQUIRE(entries[3].type == EditorPanelType::Assets);
        REQUIRE(entries[4].type == EditorPanelType::Inspector);
        REQUIRE(root->GetDockSpace()->GetSubWindows().empty());
        for (const auto size : {vec2(640, 360), vec2(1920, 1080)})
        {
            window->SetSize(size.x, size.y);
            PaintWindow(window);
            auto area = [&](size_t i) { return entries[i].tab->GetParent()->GetParentStack()->GetPaintGeometry(); };
            const auto scene = area(0), game = area(1), hierarchy = area(2), assets = area(3), inspector = area(4);
            REQUIRE(scene.size.x > 0);
            REQUIRE(scene.size.y > 0);
            REQUIRE(scene.position.x == Catch::Approx(game.position.x));
            REQUIRE(scene.size.x == Catch::Approx(game.size.x));
            REQUIRE(scene.position.y + scene.size.y < game.position.y);
            REQUIRE(game.position.x + game.size.x < hierarchy.position.x);
            REQUIRE(hierarchy.position.x + hierarchy.size.x < assets.position.x);
            REQUIRE(assets.position.x + assets.size.x < inspector.position.x);
            REQUIRE(hierarchy.position.y == Catch::Approx(scene.position.y));
            REQUIRE(hierarchy.size.y == Catch::Approx(assets.size.y));
            REQUIRE(hierarchy.size.y == Catch::Approx(inspector.size.y));
            REQUIRE(hierarchy.position.y + hierarchy.size.y == Catch::Approx(game.position.y + game.size.y));
        }
        // 场景加载、运行状态通知不能重建布局，也不能自动重开用户已关闭的面板。
        root->ClosePanel(entries[0].id);
        root->SetProjectOpen(true);
        REQUIRE(root->GetPanels().size() == 4);
        REQUIRE(root->GetPanel(entries[0].id) == nullptr);
        lastID = entries.back().id;
        root->SetProjectOpen(false);
        REQUIRE(root->GetPanels().empty());
        REQUIRE(FindWidgets<DockTabStack>(root).empty());
        REQUIRE(root->GetDockSpace()->GetLayoutRule() == LayoutRule::Horizontal);
    }
}

TEST_CASE("DockSpace only accepts dock drops while empty", "[editor][docking]")
{
    auto source = CreateWidget<DockSpace>();
    auto sourceStack = CreateWidget<DockTabStack>();
    auto tab = CreateWidget<DockTab>("Dragged");
    source->AddChild(sourceStack);
    sourceStack->OpenTab(tab);
    auto operation = CreateRef<DockDragDropOperation>(tab, vec2(0.5f), vec2(100.0f));
    auto target = CreateWidget<DockSpace>();
    auto existingStack = CreateWidget<DockTabStack>();
    const WidgetGeometry geometry{.size = vec2(100.0f)};
    PointerEvent pointer(vec2(5.0f, 50.0f), MouseButton::Left, {});
    DragDropEvent event(pointer, operation);

    SECTION("非空容器在没有绘制间隔时也拒绝拖入和放置")
    {
        target->AddChild(existingStack);
        REQUIRE_FALSE(target->OnDragOver(geometry, event).IsHandled());
        REQUIRE_FALSE(target->OnDrop(geometry, event).IsHandled());
        REQUIRE(tab->GetParent() == sourceStack->GetDockTabBar());
        REQUIRE(FindWidgets<DockTabStack>(target) == std::vector{existingStack});
    }

    SECTION("拖入后新增面板时放置重新检查并清除旧方向")
    {
        REQUIRE(target->OnDragOver(geometry, event).IsHandled());
        target->AddChild(existingStack);
        REQUIRE_FALSE(target->OnDrop(geometry, event).IsHandled());
        target->RemoveChild(existingStack);
        REQUIRE_FALSE(target->OnDrop(geometry, event).IsHandled());
        REQUIRE(tab->GetParent() == sourceStack->GetDockTabBar());
    }

    SECTION("非空容器拒绝拖入时清除旧方向")
    {
        REQUIRE(target->OnDragOver(geometry, event).IsHandled());
        target->AddChild(existingStack);
        REQUIRE_FALSE(target->OnDragOver(geometry, event).IsHandled());
        target->RemoveChild(existingStack);
        REQUIRE_FALSE(target->OnDrop(geometry, event).IsHandled());
    }

    SECTION("空容器仍能接收浮动面板")
    {
        sourceStack->GetDockTabBar()->RemoveTab(tab);
        operation->FloatTab(event);
        REQUIRE(target->OnDragOver(geometry, event).IsHandled());
        REQUIRE(target->OnDrop(geometry, event).IsHandled());
        const auto stacks = FindWidgets<DockTabStack>(target);
        REQUIRE(stacks.size() == 1);
        REQUIRE(stacks.front()->GetDockTabBar()->GetTabCount() == 1);
        REQUIRE(tab->GetParent() == stacks.front()->GetDockTabBar());
    }

    SECTION("非停靠拖拽不能使用旧的停靠方向")
    {
        REQUIRE(target->OnDragOver(geometry, event).IsHandled());
        DragDropEvent otherEvent(pointer, CreateRef<DragDropOperation>());
        REQUIRE_FALSE(target->OnDrop(geometry, otherEvent).IsHandled());
        REQUIRE(tab->GetParent() == sourceStack->GetDockTabBar());
    }
}

TEST_CASE("Docking hit paths include blank panel edges and preserve child button hits", "[editor][docking]")
{
    ScopedUISystem scopedSystem;
    auto root = CreateWidget<DockSpace>();
    auto button = CreateWidget<StyledButton>();
    button->SetStyle({.minimumSize = vec2(80.0f, 24.0f)});
    auto body = CreateWidget<Panel>();
    body->SetLayoutRule(LayoutRule::Vertical);
    body->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)[button]);
    body->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow)[CreateWidget<Panel>()]);
    auto target = MakeDockStack("Target", body);
    root->AddChild(target);
    auto window = MakeDockWindow(root);
    PaintWindow(window);

    auto geometry = target->GetPaintGeometry();
    const auto tabBar = target->GetDockTabBar()->GetPaintGeometry();
    const float top = tabBar.position.y + tabBar.size.y;
    for (const vec2 position : {
        vec2(geometry.position.x + 0.5f, (top + geometry.position.y + geometry.size.y) * 0.5f),
        vec2(geometry.position.x + geometry.size.x - 0.5f, top + 100.0f),
        vec2(geometry.Center().x, top + 2.0f),
        vec2(geometry.Center().x, geometry.position.y + geometry.size.y - 0.5f)})
    {
        const WidgetPath path = UISystem::Instance().LocateWidgetsInWindow(window, position);
        REQUIRE(path.ContainsWidget(target));
    }
    const auto buttonPath = UISystem::Instance().LocateWidgetsInWindow(window, button->GetPaintGeometry().Center());
    REQUIRE(buttonPath.ContainsWidget(target));
    REQUIRE(buttonPath.widgets.back().widget == button);

    auto source = MakeDockStack("Source");
    auto sourceTab = CreateWidget<DockTab>("Dragged");
    source->OpenTab(sourceTab);
    auto sourceRoot = CreateWidget<DockSpace>();
    sourceRoot->AddChild(source);
    auto operation = CreateRef<DockDragDropOperation>(sourceTab, vec2(0.5f), vec2(200.0f));
    // 标题栏样式可以比标签本身更高；停靠区域仍从真实标题栏底部开始。
    window->GetTheme()->SetStyle<BoxStyle>(EditorStyleNames::DockTabBar, {.minimumSize = vec2(0.0f, 90.0f)});
    PaintWindow(window);
    PointerEvent pointer(vec2(320.0f, 50.0f), MouseButton::Left, {});
    DragDropEvent event(pointer, operation);
    REQUIRE_FALSE(target->OnDrop(target->GetPaintGeometry(), event).IsHandled());
}

TEST_CASE("Docking blank edges accept floating tabs in all four directions", "[editor][docking]")
{
    ScopedUISystem scopedSystem;
    for (const auto direction : {DockNode::Left, DockNode::Right, DockNode::Top, DockNode::Bottom})
    {
        CAPTURE(direction);
        auto root = CreateWidget<DockSpace>();
        auto source = MakeDockStack("Source");
        auto target = MakeDockStack("Target");
        root->AddChild(source);
        root->AddChild(target);
        auto tab = CreateWidget<DockTab>("Dragged");
        source->OpenTab(tab);
        auto operation = CreateRef<DockDragDropOperation>(tab, vec2(0.5f), vec2(200.0f, 150.0f));
        source->GetDockTabBar()->RemoveTab(tab);
        auto window = MakeDockWindow(root);
        PaintWindow(window);
        auto geometry = target->GetPaintGeometry();
        const auto tabBar = target->GetDockTabBar()->GetPaintGeometry();
        const float top = tabBar.position.y + tabBar.size.y;
        vec2 position(geometry.Center().x, (top + geometry.position.y + geometry.size.y) * 0.5f);
        if (direction == DockNode::Left) position.x = geometry.position.x + 0.5f;
        if (direction == DockNode::Right) position.x = geometry.position.x + geometry.size.x - 0.5f;
        if (direction == DockNode::Top) position.y = top + 1.0f;
        if (direction == DockNode::Bottom) position.y = geometry.position.y + geometry.size.y - 0.5f;
        PointerEvent pointer(position, MouseButton::Left, {});
        DragDropEvent event(pointer, operation);
        operation->FloatTab(event);
        PaintWindow(window);

        const WidgetPath path = UISystem::Instance().LocateWidgetsInWindow(window, position);
        REQUIRE(path.ContainsWidget(target));
        REQUIRE(RouteDockEvent(path, event, false).IsHandled());
        REQUIRE(RouteDockEvent(path, event, true).IsHandled());
        operation->OnDrop(true, event);
        PaintWindow(window);
        auto moved = tab->GetParent()->GetParentStack()->GetPaintGeometry();
        auto remaining = target->GetPaintGeometry();
        if (direction == DockNode::Left) REQUIRE(moved.Center().x < remaining.Center().x);
        if (direction == DockNode::Right) REQUIRE(moved.Center().x > remaining.Center().x);
        if (direction == DockNode::Top) REQUIRE(moved.Center().y < remaining.Center().y);
        if (direction == DockNode::Bottom) REQUIRE(moved.Center().y > remaining.Center().y);
    }
}

TEST_CASE("Floating dock panels block blank hits but drag previews remain transparent", "[editor][docking]")
{
    ScopedUISystem scopedSystem;
    auto root = CreateWidget<DockSpace>();
    auto background = MakeDockStack("Background");
    root->AddChild(background);
    auto floatingSpace = CreateWidget<DockSpace>();
    auto floatingStack = MakeDockStack("Floating");
    floatingSpace->AddChild(floatingStack);
    auto floating = CreateWidget<DockSubWindow>(vec2(100.0f, 80.0f), vec2(240.0f, 180.0f));
    floating->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[floatingSpace]);
    floatingSpace->SetParentSubWindow(floating);
    root->AddSubWindow(floating);
    auto window = MakeDockWindow(root);
    PaintWindow(window);
    auto path = UISystem::Instance().LocateWidgetsInWindow(window, vec2(150.0f, 180.0f));
    REQUIRE(path.ContainsWidget(floatingStack));
    REQUIRE_FALSE(path.ContainsWidget(background));

    floating->SetVisibility(Visibility::HitTestInvisible);
    PaintWindow(window);
    path = UISystem::Instance().LocateWidgetsInWindow(window, vec2(150.0f, 180.0f));
    REQUIRE(path.ContainsWidget(background));
    REQUIRE_FALSE(path.ContainsWidget(floatingStack));
}

TEST_CASE("Docking cleanup preserves splitter proportions when promoting nested panels", "[editor][docking]")
{
    auto root = CreateWidget<DockSpace>();
    auto nested = CreateWidget<DockSplitter>(LayoutRule::Vertical);
    nested->AddChild(MakeDockStack("First"), 0.25f);
    nested->AddChild(MakeDockStack("Second"), 0.75f);
    root->AddChild(nested, 0.4f);
    root->AddChild(CreateWidget<DockTabStack>(), 0.6f);
    root->CleanUp();
    const auto splitters = FindWidgets<Splitter>(root);
    REQUIRE(splitters.size() == 1);
    REQUIRE(splitters.front()->GetLayoutRule() == LayoutRule::Vertical);
    REQUIRE(splitters.front()->GetChild(0).sizeFactor == Catch::Approx(0.1f));
    REQUIRE(splitters.front()->GetChild(1).sizeFactor == Catch::Approx(0.3f));
}

TEST_CASE("Docking perpendicular splits preserve their outer panel proportion", "[editor][docking]")
{
    auto root = CreateWidget<DockSpace>();
    auto target = MakeDockStack("Target");
    root->AddChild(MakeDockStack("Other"), 0.25f);
    root->AddChild(target, 0.75f);
    root->PlaceNode(MakeDockStack("New"), DockNode::Top, target);
    const auto splitters = FindWidgets<Splitter>(root);
    REQUIRE(splitters.size() == 2);
    REQUIRE(splitters.front()->GetChild(0).sizeFactor == Catch::Approx(0.25f));
    REQUIRE(splitters.front()->GetChild(1).sizeFactor == Catch::Approx(0.75f));
}

TEST_CASE("Scene panels preserve hierarchy selection and texture-space viewport clicks")
{
    World world;
    const Entity entity = world.SpawnEntity();
    std::vector<Entity> selection;
    std::optional<vec2> clickedUV;
    auto hierarchy = CreateWidget<SceneHierarchyPanel>(&world);
    hierarchy->SetOnSelectionChanged([&](const auto &value) { selection = value; });
    auto view = CreateWidget<SceneViewPanel>([&](vec2 uv) { clickedUV = uv; });
    hierarchy->SelectEntity(entity);
    REQUIRE(selection == std::vector{entity});
    hierarchy->ClearSelection();
    REQUIRE(selection.empty());

    PointerEvent down(vec2(25.0f, 75.0f), MouseButton::Left, {MouseButton::Left});
    REQUIRE(view->GetViewport()->OnMouseButtonDown({.size = vec2(100.0f)}, down).IsHandled());
    REQUIRE(clickedUV.has_value());
    REQUIRE(*clickedUV == vec2(0.25f, 0.25f));
}

TEST_CASE("GameView owns its toolbar and switches content with main camera validity")
{
    ScopedUISystem scopedSystem;
    int starts = 0, stops = 0;
    auto view = CreateWidget<GameViewPanel>([&] { ++starts; }, [&] { ++stops; });
    REQUIRE_FALSE(view->GetStartButton()->IsEnabled());
    REQUIRE_FALSE(view->GetStopButton()->IsEnabled());
    REQUIRE_FALSE(view->HasPicture());
    World world;
    CameraComponent camera;
    camera.isMainCamera = true;
    auto entity = world.SpawnEntity(TransformComponent{}, camera);
    view->Update(&world, false);
    Click(view->GetStartButton());
    REQUIRE(starts == 1);
    view->Update(&world, true);
    REQUIRE(view->HasPicture());
    REQUIRE_FALSE(view->GetStartButton()->IsEnabled());
    REQUIRE(view->GetStopButton()->IsEnabled());
    Click(view->GetStopButton());
    REQUIRE(stops == 1);
    entity.RemoveComponent<CameraComponent>();
    view->Update(&world, true);
    REQUIRE_FALSE(view->HasPicture());
    view->CaptureFrame();
    REQUIRE(view->RenderScene(0, false) == nullptr);
}

TEST_CASE("Panel close buttons defer removal and only the last GameView stops play", "[editor][panels]")
{
    ScopedUISystem scopedSystem;
    int closed = 0, stops = 0;
    auto root = CreateWidget<EditorRoot>(EditorRootArgs{
        .createPanel = [](EditorPanelType, EditorPanelID) { return CreateWidget<Panel>(); },
        .panelClosing = [&](EditorPanelType, const Ref<Widget> &) { ++closed; },
        .lastGameViewClosed = [&] { ++stops; },
    });
    root->SetProjectOpen(true);
    root->CloseAllPanels();
    closed = stops = 0;
    const auto a = root->OpenPanel(EditorPanelType::GameView);
    const auto b = root->OpenPanel(EditorPanelType::GameView);
    Click(root->GetPanels().front().tab->GetCloseButton());
    REQUIRE(root->GetPanel(a) != nullptr);
    root->ProcessCommands();
    REQUIRE(root->GetPanel(a) == nullptr);
    REQUIRE(root->GetPanel(b) != nullptr);
    REQUIRE(stops == 0);
    root->ClosePanel(b);
    REQUIRE(closed == 2);
    REQUIRE(stops == 1);
    REQUIRE(FindWidgets<DockSubWindow>(root).empty());
}

TEST_CASE("DockTab closing preserves adjacent active content and removes empty stacks", "[editor][panels]")
{
    auto root = CreateWidget<DockSpace>();
    auto stack = CreateWidget<DockTabStack>();
    root->AddChild(stack);
    auto a = CreateWidget<DockTab>("A"), b = CreateWidget<DockTab>("B"), c = CreateWidget<DockTab>("C");
    a->SetTabContent(CreateWidget<Panel>());
    b->SetTabContent(CreateWidget<Panel>());
    c->SetTabContent(CreateWidget<Panel>());
    stack->OpenTab(a); stack->OpenTab(b); stack->OpenTab(c);
    auto bar = stack->GetDockTabBar();
    bar->BringTabToFront(b);
    bar->CloseTab(a);
    REQUIRE(b->GetParent() == bar);
    REQUIRE(Children(stack).front().widget != nullptr);
    bar->CloseTab(b);
    REQUIRE(bar->GetTabCount() == 1);
    REQUIRE(c->GetParent() == bar);
    bar->CloseTab(c);
    REQUIRE(FindWidgets<DockTabStack>(root).empty());
}

TEST_CASE("Independent viewport panels keep camera identities and skip unavailable scenes", "[editor][viewport]")
{
    auto a = CreateWidget<SceneViewPanel>();
    auto b = CreateWidget<SceneViewPanel>();
    auto game = CreateWidget<GameViewPanel>();
    REQUIRE(a->GetCamera().GetID() != b->GetCamera().GetID());
    REQUIRE(a->GetCamera().GetID() != game->GetCamera().GetID());
    a->GetCamera().SetPosition(vec3(7, 8, 9));
    REQUIRE(b->GetCamera().GetPosition() != a->GetCamera().GetPosition());
    a->CaptureFrame();
    a->RequestPick(17, vec2(0.5f));
    a->InvalidatePicking();
    REQUIRE(a->GetLatestPickToken() == 0);
    REQUIRE(a->RenderScene(0, false) == nullptr);
}

TEST_CASE("Preview raises floating panels before a child handles the click", "[editor][panels]")
{
    ScopedUISystem scopedSystem;
    auto root = CreateWidget<DockSpace>();
    auto back = CreateWidget<DockSubWindow>(vec2(10, 10), vec2(250, 220));
    auto front = CreateWidget<DockSubWindow>(vec2(280, 10), vec2(250, 220));
    auto button = CreateWidget<StyledButton>();
    back->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[button]);
    front->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[CreateWidget<Panel>()]);
    root->AddSubWindow(back);
    root->AddSubWindow(front);
    auto window = MakeDockWindow(root);
    UISystem::Instance().AddWindow(window);
    PaintWindow(window);
    REQUIRE(root->GetSubWindows().back() == front);
    UISystem::Instance().OnMouseButtonDown(window, button->GetPaintGeometry().Center(), MouseButton::Left);
    REQUIRE(root->GetSubWindows().back() == back);
    REQUIRE(button->IsPressed());
    REQUIRE(UISystem::Instance().WidgetHasMouseCapture(button));
    UISystem::Instance().ClearWidgetInteraction(back);
    REQUIRE_FALSE(UISystem::Instance().WidgetHasMouseCapture(button));
    REQUIRE_FALSE(button->IsPressed());
    REQUIRE_FALSE(UISystem::Instance().LocateWidgetsInWindow(window, vec2(30, 50)).ContainsWidget(button));
}

TEST_CASE("Inspector reflects live component values and resolves UUID in the current world", "[editor][inspector]")
{
    Reflection::RegisterEngine();
    World edit, play;
    auto original = edit.SpawnEntity(TransformComponent{vec3(1, 2, 3)}, TagComponent{"First", "Player"}, CameraComponent{});
    const auto uuid = original.GetUUID();
    auto inspector = CreateWidget<InspectorPanel>();
    inspector->Update(&edit);
    REQUIRE(inspector->GetSections().empty());
    inspector->SetSelection(uuid);
    inspector->Update(&edit);
    REQUIRE(inspector->GetSelection() == uuid);
    REQUIRE(inspector->GetSections().size() == 3);
    REQUIRE(inspector->GetSections()[0].name == "TransformComponent");
    REQUIRE(inspector->GetSections()[0].properties[0].value == "(1, 2, 3)");
    auto groups = FindWidgets<ExpandableArea>(inspector);
    REQUIRE(groups.size() == 3);
    groups.front()->SetExpanded(false);
    original.GetComponent<TransformComponent>().position.x = 7;
    inspector->Update(&edit);
    REQUIRE(inspector->GetSections()[0].properties[0].value == "(7, 2, 3)");
    REQUIRE(FindWidgets<ExpandableArea>(inspector).front() == groups.front());
    REQUIRE_FALSE(groups.front()->IsExpanded());
    original.RemoveComponent<CameraComponent>();
    inspector->Update(&edit);
    REQUIRE(inspector->GetSections().size() == 2);
    REQUIRE_FALSE(FindWidgets<ExpandableArea>(inspector).front()->IsExpanded());
    auto copied = play.SpawnEntityWithUUID(uuid);
    copied.AddComponent(TransformComponent{vec3(20, 30, 40)});
    inspector->Update(&play);
    REQUIRE(inspector->GetSections().size() == 1);
    REQUIRE(inspector->GetSections()[0].properties[0].value == "(20, 30, 40)");
    edit.DestroyEntity(original);
    inspector->Update(&edit);
    REQUIRE(inspector->GetSections().empty());
    inspector->SetSelection(UUID{0});
    inspector->Update(nullptr);
    REQUIRE(inspector->GetSelection() == UUID{0});
}
