#include <catch2/catch_test_macros.hpp>
#include "editor/Project/EditorProjectSession.h"
#include "editor/Project/ProjectExporter.h"
#include "editor/Resource/EditorAssetManager.h"
#include "editor/Function/UI/AssetBrowserPanel.h"
#include "editor/Function/UI/AssetDragDropOperation.h"
#include "editor/Function/UI/SceneHierarchyPanel.h"
#include "Function/UI/MenuItem.h"
#include "Function/UI/UISystem.h"
#include "Function/UI/Window.h"
#include "Function/UI/PopupLayer.h"
#include "Function/UI/DrawElementList.h"
#include "editor/Function/UI/EditorTheme.h"
#include "editor/Function/UI/SceneViewPanel.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"
#include "Resource/MaterialAsset.h"
#include "EngineReflGenerate.h"
#include <stb_image_write.h>

using namespace Zafkiel;

namespace
{
struct Fixture
{
    Path root = std::filesystem::temp_directory_path() / ("zafkiel-asset-workflow-" + std::to_string(static_cast<uint64>(UUID{})));
    Fixture()
    {
        Reflection::RegisterEngine();
        Scene scene("{}");
        CameraComponent camera;
        camera.isMainCamera = true;
        scene.GetWorld().SpawnEntity(TransformComponent{vec3(0, 0, 4)}, camera);
        FileSystem::SaveText(root / "project/assets/main.zaf", scene.Serialize());
        auto metadata = CreateRef<FileAssetMetadata>(AssetHandle{1}, AssetType::Scene, Path("main.zaf"));
        FileSystem::SaveText(root / "project/assets/main.zaf.meta", CreateAssetMetadataSerializer(AssetType::Scene)->Serialize(metadata));
        std::filesystem::create_directories(root / "project/assets/models");
        ProjectConfig config;
        config.name = "Workflow fixture";
        config.startScene = AssetHandle{1};
        Project(config, root / "project/project.yaml").Save();
#ifdef _WIN32
        FileSystem::SaveText(root / "template/runtime.exe", "fake executable");
#else
        FileSystem::SaveText(root / "template/runtime", "fake executable");
#endif
        FileSystem::SaveText(root / "template/assets/shaders/PresentVS.glsl", "fixture");
        FileSystem::SaveText(root / "template/ScriptCore.dll", "fixture");
    }
    ~Fixture() { std::error_code error; std::filesystem::remove_all(root, error); }
    Ref<Project> ProjectFile() { return Project::Load(root / "project/project.yaml"); }
    AssetHandle ImportTriangle(EditorProjectSession &session)
    {
        const auto file = root / "download/triangle.obj";
        FileSystem::SaveText(file, "o Triangle\nv -1.0 -1.0 0.0\nv 1.0 -1.0 0.0\nv 0.0 1.0 0.0\nf 1 2 3\n");
        REQUIRE(session.ImportModel(file, "models", ShaderFamily::PBR));
        return EditorAssetManager::Instance().GetRegisteredAsset("models/triangle_generated/model/triangle.model");
    }
};

std::vector<Ref<MenuItem>> MenuItems(const Ref<Widget> &widget)
{
    std::vector<Ref<MenuItem>> items;
    if (widget.Is<MenuItem>()) items.push_back(widget.As<MenuItem>());
    std::vector<ArrangedWidget> children;
    widget->ArrangeChildren({.size = vec2(600, 400)}, children);
    for (const auto &child : children)
    {
        auto nested = MenuItems(child.widget);
        items.insert(items.end(), nested.begin(), nested.end());
    }
    return items;
}

void Click(const Ref<Widget> &widget)
{
    const WidgetGeometry geometry{.size = vec2(300, 32)};
    WidgetPath path;
    path.Add({widget, geometry});
    PointerEvent down(vec2(10), MouseButton::Left, {MouseButton::Left});
    UISystem::Instance().ProcessReply(widget->OnMouseButtonDown(geometry, down), path, &down);
    PointerEvent up(vec2(10), MouseButton::Left, {});
    UISystem::Instance().ProcessReply(widget->OnMouseButtonUp(geometry, up), path, &up);
}
}

TEST_CASE("External models and textures import into the selected project folder without source dependencies")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    const auto source = fixture.root / "download";
    FileSystem::SaveText(source / "triangle.obj", "mtllib triangle.mtl\no Triangle\nv -1.0 -1.0 0.0\nv 1.0 -1.0 0.0\nv 0.0 1.0 0.0\nvt 0.0 0.0\nvt 1.0 0.0\nvt 0.5 1.0\nvn 0.0 0.0 1.0\nusemtl Surface\nf 1/1/1 2/2/1 3/3/1\n");
    FileSystem::SaveText(source / "triangle.mtl", "newmtl Surface\nKd 1 1 1\nmap_Kd albedo.png\n");
    const unsigned char pixel[] = {180, 90, 45, 255};
    REQUIRE(stbi_write_png((source / "albedo.png").string().c_str(), 1, 1, 4, pixel, 4));
    REQUIRE(session.ImportModel(source / "triangle.obj", "models", ShaderFamily::PBR));
    auto &assets = EditorAssetManager::Instance();
    const auto handle = assets.GetRegisteredAsset("models/triangle_generated/model/triangle.model");
    REQUIRE(static_cast<uint64>(handle) != 0);
    REQUIRE(assets.LoadAsset(handle));
    REQUIRE(std::filesystem::is_regular_file(fixture.root / "project/assets/models/triangle_generated/source_textures/1_albedo.png"));
    std::filesystem::rename(source, fixture.root / "download-offline");
    REQUIRE(assets.RegisterAssets(session.GetProject()->GetAssetDirectory()));
    REQUIRE(assets.LoadAsset(handle));
    const auto before = FileSystem::ReadText(assets.GetAssetPath(handle));
    REQUIRE_FALSE(session.ImportModel(fixture.root / "download-offline/triangle.obj", "models", ShaderFamily::Unlit));
    REQUIRE(FileSystem::ReadText(assets.GetAssetPath(handle)) == before);
    REQUIRE_FALSE(session.ImportModel(fixture.root / "download-offline/triangle.obj", "../escape", ShaderFamily::PBR));
    FileSystem::SaveText(fixture.root / "bad.obj", "not a model");
    REQUIRE_FALSE(session.ImportModel(fixture.root / "bad.obj", "models", ShaderFamily::PBR));
    REQUIRE_FALSE(std::filesystem::exists(fixture.root / "project/assets/models/bad_generated"));
    FileSystem::SaveText(fixture.root / "download-offline/broken.obj", FileSystem::ReadText(fixture.root / "download-offline/triangle.obj"));
    std::filesystem::rename(fixture.root / "download-offline/albedo.png", fixture.root / "download-offline/albedo.offline");
    REQUIRE_FALSE(session.ImportModel(fixture.root / "download-offline/broken.obj", "models", ShaderFamily::PBR));
    REQUIRE_FALSE(std::filesystem::exists(fixture.root / "project/assets/models/broken_generated"));
    REQUIRE(assets.IsAssetValid(handle));
}

TEST_CASE("Model instances attach locally, reject invalid requests and survive scene save and reload")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.InstantiateModel(AssetHandle{99}) == UUID{0});
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    const auto model = fixture.ImportTriangle(session);
    REQUIRE(session.InstantiateModel(model) == UUID{0});
    REQUIRE(session.OpenScene(AssetHandle{1}));
    auto *world = session.GetWorld();
    const auto before = world->AllEntities().size();
    REQUIRE(session.InstantiateModel(AssetHandle{99}) == UUID{0});
    REQUIRE(session.InstantiateModel(AssetHandle{1}) == UUID{0});
    REQUIRE(session.InstantiateModel(model, UUID{99}) == UUID{0});
    REQUIRE(world->AllEntities().size() == before);
    auto parent = world->SpawnEntity(TransformComponent{vec3(10, 2, 0)}, TagComponent{"Parent", ""});
    const UUID rootID = session.InstantiateModel(model);
    const UUID childID = session.InstantiateModel(model, parent.GetUUID());
    REQUIRE(rootID != UUID{0});
    REQUIRE(childID != UUID{0});
    REQUIRE_FALSE(world->GetEntityByUUID(rootID).HasParent());
    REQUIRE(world->GetEntityByUUID(childID).GetParent() == parent);
    REQUIRE(glm::length(vec3(world->GetEntityByUUID(childID).GetWorldMatrix()[3]) - vec3(10, 2, 0)) < 0.0001f);
    REQUIRE(session.HasUnsavedChanges());
    REQUIRE(session.SaveScene());
    REQUIRE_FALSE(session.HasUnsavedChanges());
    auto &assets = EditorAssetManager::Instance();
    const auto sceneMetadata = assets.GetAssetMetadata(AssetHandle{1});
    const auto mesh = assets.GetRegisteredAsset("models/triangle_generated/meshes/mesh_0.mesh");
    REQUIRE(std::ranges::find(sceneMetadata->dependencies, mesh) != sceneMetadata->dependencies.end());
    REQUIRE(session.CloseProject());
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    REQUIRE(session.OpenScene(AssetHandle{1}));
    world = session.GetWorld();
    REQUIRE(world->HasEntity(rootID));
    REQUIRE(world->HasEntity(childID));
    REQUIRE(world->GetEntityByUUID(childID).GetParent().GetUUID() == parent.GetUUID());
    REQUIRE(session.StartRuntime());
    const auto runtimeCount = session.GetWorld()->AllEntities().size();
    REQUIRE(session.InstantiateModel(model) == UUID{0});
    REQUIRE(session.GetWorld()->AllEntities().size() == runtimeCount);
    session.StopRuntime();
}

TEST_CASE("Model drag routes to hierarchy rows and blank roots without immediate World mutation")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    const auto model = fixture.ImportTriangle(session);
    REQUIRE(session.CreateScene());
    auto *world = session.GetWorld();
    UISystem::Init();
    auto browser = CreateWidget<AssetBrowserPanel>(session.GetProject()->GetAssetDirectory());
    // 目录和场景文件不启动模型拖放。
    PointerEvent pointer(vec2(10), MouseButton::Left, {MouseButton::Left});
    REQUIRE_FALSE(browser->GetList()->GetRows().front()->OnMouseButtonDown({}, pointer).GetDragDetector());
    REQUIRE(browser->Navigate("models/triangle_generated/model"));
    REQUIRE(browser->GetList()->GetVisibleItems().size() == 1);
    auto sourceRow = browser->GetList()->GetRows().front();
    REQUIRE(sourceRow->OnMouseButtonDown({}, pointer).GetDragDetector() == sourceRow);
    const auto start = sourceRow->OnDragDetected({}, pointer, vec2(10));
    REQUIRE(start.NeedReleaseMouseCapture());
    auto operation = start.GetDragDropOperation();
    REQUIRE(operation.Is<AssetDragDropOperation>());
    REQUIRE(operation.As<AssetDragDropOperation>()->GetHandle() == model);
    DragDropEvent event(pointer, operation);
    std::vector<std::function<void()>> commands;
    UUID droppedParent{99};
    auto hierarchy = CreateWidget<SceneHierarchyPanel>(world);
    hierarchy->SetOnModelDropped([&](AssetHandle handle, UUID parent) {
        droppedParent = parent;
        commands.push_back([&, handle, parent] { REQUIRE(session.InstantiateModel(handle, parent) != UUID{0}); });
    });
    auto window = CreateRef<Window>();
    window->SetSize(500, 400);
    window->SetTheme(EditorTheme::Create(nullptr));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[hierarchy]);
    auto paint = [&] { std::vector<DrawElementList> draws; window->DrawWindow(draws); };
    paint();
    auto route = [&](vec2 position, bool drop, Ref<DragDropOperation> payload) {
        auto path = UISystem::Instance().LocateWidgetsInWindow(window, position);
        PointerEvent point(position, MouseButton::Left, {});
        DragDropEvent drag(point, payload);
        for (const auto &arranged : path.widgets | std::views::reverse)
        {
            auto reply = drop ? arranged.widget->OnDrop(arranged.widgetGeometry, drag)
                              : arranged.widget->OnDragOver(arranged.widgetGeometry, drag);
            if (reply.IsHandled()) return true;
        }
        return false;
    };
    const auto parent = hierarchy->GetTreeView()->GetVisibleItems().front();
    const auto rowPoint = hierarchy->GetTreeView()->GetRows().front()->GetPaintGeometry().Center();
    const auto before = world->AllEntities().size();
    REQUIRE(route(rowPoint, false, operation));
    REQUIRE(route(rowPoint, true, operation));
    REQUIRE(droppedParent == parent.GetUUID());
    REQUIRE(commands.size() == 1);
    REQUIRE(world->AllEntities().size() == before);
    for (auto &command : std::exchange(commands, {})) command();
    REQUIRE(parent.HasChildren());
    hierarchy->Refresh();
    paint();
    const auto area = hierarchy->GetPaintGeometry();
    const auto blank = area.position + area.size - vec2(10);
    REQUIRE(route(blank, true, operation));
    REQUIRE(droppedParent == UUID{0});
    for (auto &command : std::exchange(commands, {})) command();
    const auto savedCount = world->AllEntities().size();
    REQUIRE(session.HasUnsavedChanges());
    REQUIRE(session.SaveScene());
    const auto newScene = EditorAssetManager::Instance().GetRegisteredAsset("NewScene.zaf");
    REQUIRE(session.OpenScene(AssetHandle{1}));
    REQUIRE(session.OpenScene(newScene));
    REQUIRE(session.GetWorld()->AllEntities().size() == savedCount);
    hierarchy->SetWorld(session.GetWorld());
    REQUIRE_FALSE(route(blank, true, CreateRef<AssetDragDropOperation>(AssetHandle{1}, session.GetProject()->GetAssetDirectory())));
    REQUIRE_FALSE(route(blank, true, CreateRef<AssetDragDropOperation>(model, fixture.root / "other-project")));
    REQUIRE_FALSE(route(blank, true, CreateRef<DragDropOperation>()));
    hierarchy->SetModelDropEnabled(false);
    REQUIRE_FALSE(route(blank, true, operation));
    hierarchy->SetModelDropEnabled(true);
    // 空 World 的空白区域仍可成为根级拖放目标；没有活动 World 时拒绝。
    World empty;
    hierarchy->SetWorld(&empty);
    paint();
    REQUIRE(route(blank, true, operation));
    REQUIRE(droppedParent == UUID{0});
    commands.clear();
    hierarchy->SetWorld(nullptr);
    REQUIRE_FALSE(hierarchy->OnDrop({}, event).IsHandled());
    UISystem::Destroy();
}

TEST_CASE("Asset browser context actions defer imports and select the project startup scene")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    UISystem::Init();
    std::vector<std::function<void()>> commands;
    Path selectedFolder;
    ShaderFamily selectedFamily = ShaderFamily::Unlit;
    int calls = 0;
    auto panel = CreateWidget<AssetBrowserPanel>(session.GetProject()->GetAssetDirectory(), std::function<void(AssetHandle)>{},
        [&](std::function<void()> action) { commands.push_back(MoveTemp(action)); },
        [&](Path folder, ShaderFamily family) { selectedFolder = folder; selectedFamily = family; ++calls; },
        [&](AssetHandle handle) { REQUIRE(session.SetStartScene(handle)); });
    auto window = CreateRef<Window>();
    window->SetSize(640, 400);
    window->SetTheme(EditorTheme::Create(nullptr));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[panel]);
    std::vector<DrawElementList> draws;
    window->DrawWindow(draws);
    auto row = panel->GetList()->GetRows().front();
    auto rowGeometry = row->GetPaintGeometry();
    PointerEvent right(rowGeometry.Center(), MouseButton::Right, {MouseButton::Right});
    REQUIRE(row->OnMouseButtonDown(rowGeometry, right).IsHandled());
    REQUIRE(panel->GetList()->GetSelectionModel().GetSelectedItems().front().path == "models");
    REQUIRE(window->GetPopupLayer()->GetEntries().size() == 1);
    REQUIRE(MenuItems(window->GetPopupLayer()->GetEntries().front().root).size() == 3);
    UISystem::Instance().DismissAllPopups(window);
    auto items = MenuItems(panel->BuildContextMenu(AssetBrowserEntry{.path = "models", .directory = true}));
    REQUIRE(items.size() == 3);
    for (size_t index = 0; index < items.size(); ++index)
    {
        Click(items[index]);
        REQUIRE(calls == static_cast<int>(index));
        for (auto &command : std::exchange(commands, {})) command();
        REQUIRE(selectedFolder == "models");
        constexpr std::array families{ShaderFamily::PBR, ShaderFamily::BlinnPhong, ShaderFamily::Unlit};
        REQUIRE(selectedFamily == families[index]);
    }
    REQUIRE(panel->Navigate("models"));
    draws.clear();
    window->DrawWindow(draws);
    REQUIRE(panel->OnMouseButtonDown(panel->GetPaintGeometry(), right).IsHandled());
    REQUIRE(window->GetPopupLayer()->GetEntries().size() == 1);
    UISystem::Instance().DismissAllPopups(window);
    Click(MenuItems(panel->BuildContextMenu()).front());
    for (auto &command : std::exchange(commands, {})) command();
    REQUIRE(selectedFolder == "models");
    auto sceneMenu = panel->BuildContextMenu(AssetBrowserEntry{.path = "main.zaf", .handle = AssetHandle{1}});
    Click(MenuItems(sceneMenu).front());
    for (auto &command : std::exchange(commands, {})) command();
    REQUIRE(fixture.ProjectFile()->GetStartScene() == AssetHandle{1});
    window = nullptr;
    panel = nullptr;
    UISystem::Destroy();
}

TEST_CASE("Hierarchy deletion is deferred, removes complete model subtrees and persists without deleting assets")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    REQUIRE(session.CreateScene());
    const auto scene = EditorAssetManager::Instance().GetRegisteredAsset("NewScene.zaf");
    const auto model = fixture.ImportTriangle(session);
    const auto id = session.InstantiateModel(model);
    auto *world = session.GetWorld();
    const auto root = world->GetEntityByUUID(id);
    REQUIRE(root.HasChildren());
    const auto child = root.GetChildren().front().GetUUID();
    const auto survivor = world->SpawnEntity(TransformComponent{}).GetUUID();
    REQUIRE(session.SaveScene());
    REQUIRE(session.StartRuntime());
    REQUIRE_FALSE(session.DeleteEntity(id));
    session.StopRuntime();
    UISystem::Init();
    std::vector<std::function<void()>> commands;
    auto hierarchy = CreateWidget<SceneHierarchyPanel>(world);
    hierarchy->SetOnDeleteEntity([&](UUID entity) { commands.push_back([&, entity] {
        REQUIRE(session.DeleteEntity(entity)); hierarchy->Refresh();
    }); });
    hierarchy->SetModelDropEnabled(false);
    REQUIRE_FALSE(hierarchy->BuildContextMenu(id));
    hierarchy->SetModelDropEnabled(true);
    auto menu = hierarchy->BuildContextMenu(id);
    REQUIRE(menu);
    Click(MenuItems(menu).front());
    REQUIRE(world->HasEntity(id));
    REQUIRE(commands.size() == 1);
    for (auto &command : std::exchange(commands, {})) command();
    REQUIRE_FALSE(world->HasEntity(id));
    REQUIRE_FALSE(world->HasEntity(child));
    REQUIRE(world->HasEntity(survivor));
    REQUIRE_FALSE(session.DeleteEntity(id));
    REQUIRE_FALSE(hierarchy->BuildContextMenu(id));
    REQUIRE(session.HasUnsavedChanges());
    REQUIRE(EditorAssetManager::Instance().LoadAsset(model));
    REQUIRE(session.SaveScene());
    hierarchy->SetWorld(nullptr);
    REQUIRE(session.OpenScene(AssetHandle{1}));
    REQUIRE(session.OpenScene(scene));
    REQUIRE_FALSE(session.GetWorld()->HasEntity(id));
    REQUIRE(session.GetWorld()->HasEntity(survivor));
    hierarchy = nullptr; menu = nullptr;
    UISystem::Destroy();
}

TEST_CASE("Framing a scaled model fits its subtree and clipping range without changing scene transforms")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    REQUIRE(session.CreateScene());
    const auto id = session.InstantiateModel(fixture.ImportTriangle(session));
    session.GetWorld()->GetEntityByUUID(id).GetComponent<TransformComponent>().scale = vec3(2000);
    REQUIRE(session.SaveScene());
    auto view = CreateWidget<SceneViewPanel>();
    REQUIRE(view->FrameEntity(*session.GetWorld(), id));
    REQUIRE(view->GetCamera().GetPerspectiveFarClip() > 10000);
    REQUIRE(view->GetCamera().GetPerspectiveNearClip() > 0);
    REQUIRE_FALSE(session.HasUnsavedChanges());
    REQUIRE_FALSE(view->FrameEntity(*session.GetWorld(), UUID{0}));
}

TEST_CASE("New scenes register immediately, avoid collisions and preserve unsaved scenes on cancellation")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE_FALSE(session.CreateScene());
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    REQUIRE_FALSE(session.CreateScene("../escape"));
    REQUIRE_FALSE(session.CreateScene("missing-folder"));
    REQUIRE_FALSE(session.HasScene());
    REQUIRE(session.CreateScene());
    auto &assets = EditorAssetManager::Instance();
    const auto handle = assets.GetRegisteredAsset("NewScene.zaf");
    REQUIRE(handle != AssetHandle{0});
    REQUIRE(assets.GetAssetMetadata(handle)->type == AssetType::Scene);
    REQUIRE(std::filesystem::is_regular_file(fixture.root / "project/assets/NewScene.zaf.meta"));
    REQUIRE(session.HasScene());
    REQUIRE_FALSE(session.HasUnsavedChanges());
    REQUIRE(session.GetWorld()->AllEntities().size() == 2);
    REQUIRE(session.StartRuntime()); // New scenes contain a usable main camera and lighting.
    REQUIRE_FALSE(session.CreateScene());
    session.StopRuntime();
    FileSystem::SaveText(fixture.root / "project/assets/NewScene 1.zaf", "existing file");
    FileSystem::SaveText(fixture.root / "project/assets/NewScene 2.zaf.meta", "existing metadata");
    REQUIRE(session.CreateScene());
    REQUIRE(assets.GetRegisteredAsset("NewScene 3.zaf") != AssetHandle{0});
    REQUIRE(FileSystem::ReadText(fixture.root / "project/assets/NewScene 1.zaf") == "existing file");
    REQUIRE(FileSystem::ReadText(fixture.root / "project/assets/NewScene 2.zaf.meta") == "existing metadata");
    session.GetWorld()->SpawnEntity(TransformComponent{});
    auto *previous = session.GetWorld();
    session.confirmUnsaved = [] { return UnsavedDecision::Cancel; };
    REQUIRE_FALSE(session.CreateScene("models"));
    REQUIRE(session.GetWorld() == previous);
    REQUIRE(session.HasUnsavedChanges());
    REQUIRE_FALSE(std::filesystem::exists(fixture.root / "project/assets/models/NewScene.zaf"));
    session.confirmUnsaved = [] { return UnsavedDecision::Discard; };
    REQUIRE(session.CreateScene("models"));
    REQUIRE(assets.GetRegisteredAsset("models/NewScene.zaf") != AssetHandle{0});
    REQUIRE_FALSE(session.HasUnsavedChanges());
    REQUIRE(session.OpenScene(handle));
    REQUIRE(session.GetWorld()->AllEntities().size() == 2);
}

TEST_CASE("glTF masked materials preserve alpha cutoff through import and reload")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    REQUIRE(session.CreateScene());
    const auto original = Path(__FILE__).parent_path().parent_path().parent_path() /
        "sandbox/assets/models/lantern";
    const auto source = fixture.root / "download";
    std::filesystem::copy(original, source, std::filesystem::copy_options::recursive);
    auto json = FileSystem::ReadText(source / "Lantern.gltf");
    const auto index = json.find("\"pbrMetallicRoughness\"");
    REQUIRE(index != std::string::npos);
    json.insert(index, "\"alphaMode\": \"MASK\", \"alphaCutoff\": 0.37, ");
    FileSystem::SaveText(source / "Lantern.gltf", json);
    REQUIRE(session.ImportModel(source / "Lantern.gltf", "models", ShaderFamily::PBR));
    auto &assets = EditorAssetManager::Instance();
    REQUIRE(assets.RegisterAssets(session.GetProject()->GetAssetDirectory()));
    const auto model = assets.GetRegisteredAsset("models/Lantern_generated/model/Lantern.model");
    REQUIRE(session.InstantiateModel(model) != UUID{0});
    size_t checked = 0;
    session.GetWorld()->Each<MaterialComponent>([&](Entity, const MaterialComponent &component) {
        auto material = assets.LoadAsset(component.material).As<MaterialAsset>();
        REQUIRE(material);
        const auto factors = material->GetParameters().at("SurfaceFactors").vec4Value;
        REQUIRE(std::abs(factors.z - 0.37f) < 0.0001f);
        REQUIRE(factors.w == 1);
        ++checked;
    });
    REQUIRE(checked > 0);
}

TEST_CASE("Sandbox Lantern model instantiates with mesh and material references in a newly created scene")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    REQUIRE(session.CreateScene());
    const auto scene = EditorAssetManager::Instance().GetRegisteredAsset("NewScene.zaf");
    const auto source = Path(__FILE__).parent_path().parent_path().parent_path() /
        "sandbox/assets/models/lantern/Lantern.gltf";
    REQUIRE(session.ImportModel(source, "models", ShaderFamily::PBR));
    auto &assets = EditorAssetManager::Instance();
    const auto model = assets.GetRegisteredAsset("models/Lantern_generated/model/Lantern.model");
    REQUIRE(model != AssetHandle{0});
    const auto instance = session.InstantiateModel(model);
    REQUIRE(instance != UUID{0});
    const auto count = session.GetWorld()->AllEntities().size();
    size_t meshes = 0;
    session.GetWorld()->Each<MeshComponent>([&](Entity entity, const MeshComponent &mesh) {
        ++meshes;
        REQUIRE(assets.LoadAsset(mesh.mesh));
        REQUIRE(entity.HasComponent<MaterialComponent>());
        REQUIRE(assets.LoadAsset(entity.GetComponent<MaterialComponent>().material));
    });
    REQUIRE(meshes > 0);
    REQUIRE(session.SaveScene());
    REQUIRE_FALSE(assets.GetAssetMetadata(scene)->dependencies.empty());
    REQUIRE(session.OpenScene(AssetHandle{1}));
    REQUIRE(session.OpenScene(scene));
    REQUIRE(session.GetWorld()->HasEntity(instance));
    REQUIRE(session.GetWorld()->AllEntities().size() == count);
    REQUIRE(std::filesystem::is_regular_file(source)); // Import never consumes the source model.
}

TEST_CASE("Asset browser queues new scenes in the current or selected directory without an import callback")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project/project.yaml"));
    UISystem::Init();
    std::vector<std::function<void()>> commands;
    Ref<AssetBrowserPanel> panel;
    panel = CreateWidget<AssetBrowserPanel>(session.GetProject()->GetAssetDirectory(),
        std::function<void(AssetHandle)>{}, [&](auto action) { commands.push_back(MoveTemp(action)); },
        std::function<void(Path, ShaderFamily)>{}, std::function<void(AssetHandle)>{},
        [&](Path folder) { REQUIRE(session.CreateScene(folder)); panel->Refresh(); });
    // Actions run after the input event, so refreshing cannot destroy the clicked row mid-event.
    auto window = CreateRef<Window>();
    window->SetSize(640, 400);
    window->SetTheme(EditorTheme::Create(nullptr));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[panel]);
    auto menu = panel->BuildContextMenu(AssetBrowserEntry{.path = "models", .directory = true});
    REQUIRE(MenuItems(menu).size() == 1);
    Click(MenuItems(menu).front());
    REQUIRE_FALSE(session.HasScene());
    REQUIRE(commands.size() == 1);
    for (auto &command : std::exchange(commands, {})) command();
    REQUIRE(EditorAssetManager::Instance().GetRegisteredAsset("models/NewScene.zaf") != AssetHandle{0});
    REQUIRE(panel->Navigate("models"));
    menu = panel->BuildContextMenu();
    Click(MenuItems(menu).front());
    for (auto &command : std::exchange(commands, {})) command();
    REQUIRE(EditorAssetManager::Instance().GetRegisteredAsset("models/NewScene 1.zaf") != AssetHandle{0});
    REQUIRE(panel->GetList()->GetVisibleItems().size() == 2);
    window = nullptr;
    menu = nullptr;
    panel = nullptr;
    UISystem::Destroy();
}

TEST_CASE("Project export remaps portable paths and protects existing output and source folders")
{
    Fixture fixture;
    auto project = fixture.ProjectFile();
    std::string message;
    const auto output = fixture.root / "export with spaces";
    std::filesystem::create_directory(output);
    REQUIRE(ExportProject(*project, fixture.root / "template", output, GraphicsAPI::OpenGL, message));
    auto exported = Project::Load(output / "project.yaml");
    REQUIRE(exported);
    REQUIRE(exported->GetConfig().graphicsAPI == "OpenGL");
    REQUIRE(exported->GetStartScene() == project->GetStartScene());
    REQUIRE(exported->GetAssetDirectory() == output / "game/assets");
    REQUIRE(std::filesystem::is_regular_file(output / "assets/shaders/PresentVS.glsl"));
    REQUIRE(FileSystem::ReadText(output / "game/assets/main.zaf") == FileSystem::ReadText(project->GetAssetDirectory() / "main.zaf"));
    REQUIRE(FileSystem::ReadText(output / "project.yaml").find(fixture.root.string()) == std::string::npos);
    FileSystem::SaveText(output / "keep.txt", "do not overwrite");
    REQUIRE_FALSE(ExportProject(*project, fixture.root / "template", output, GraphicsAPI::Vulkan, message));
    REQUIRE(FileSystem::ReadText(output / "keep.txt") == "do not overwrite");
    REQUIRE_FALSE(ExportProject(*project, fixture.root / "template", project->GetAssetDirectory() / "build", GraphicsAPI::Vulkan, message));
    REQUIRE_FALSE(ExportProject(*project, fixture.root / "missing", fixture.root / "missing-output", GraphicsAPI::Vulkan, message));
    REQUIRE_FALSE(std::filesystem::exists(fixture.root / "missing-output"));
    project->SetStartScene(AssetHandle{999});
    REQUIRE_FALSE(ExportProject(*project, fixture.root / "template", fixture.root / "bad-start", GraphicsAPI::Vulkan, message));
}

TEST_CASE("Export rejects escaping symlinks and removes only its own incomplete staging directory")
{
    Fixture fixture;
    FileSystem::SaveText(fixture.root / "private.txt", "private");
    std::error_code error;
    std::filesystem::create_symlink(fixture.root / "private.txt", fixture.root / "project/assets/escape.txt", error);
#ifdef _WIN32
    if (error.value() == 1314) SKIP("Creating Windows symlinks requires Developer Mode or the symlink privilege");
#endif
    REQUIRE_FALSE(error);
    std::string message;
    const auto output = fixture.root / "out";
    std::filesystem::create_directory(output);
    REQUIRE_FALSE(ExportProject(*fixture.ProjectFile(), fixture.root / "template", output, GraphicsAPI::OpenGL, message));
    REQUIRE(std::filesystem::is_empty(output));
    REQUIRE(FileSystem::ReadText(fixture.root / "private.txt") == "private");
    for (const auto &entry : std::filesystem::directory_iterator(fixture.root))
        REQUIRE_FALSE(entry.path().filename().string().starts_with(".zafkiel-export-"));
}
