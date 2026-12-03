#include <catch2/catch_test_macros.hpp>
#include "editor/Project/EditorProjectSession.h"
#include "editor/Function/Scene/EditorSceneManager.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"
#include "EngineReflGenerate.h"
#include "editor/Function/UI/AssetBrowserPanel.h"

using namespace Zafkiel;

namespace
{
struct Fixture
{
    Path root = std::filesystem::temp_directory_path() /
        ("zafkiel-editor-project-" + std::to_string(static_cast<uint64>(UUID{})));
    Fixture()
    {
        Reflection::RegisterEngine();
        std::filesystem::create_directories(root / "assets/scenes");
        Scene scene("{}");
        CameraComponent camera;
        camera.isMainCamera = true;
        scene.GetWorld().SpawnEntity(TransformComponent{vec3(0, 0, 4)}, camera);
        SaveAsset("scenes/main.zaf", AssetHandle{1}, scene.Serialize());
        SaveAsset("scenes/other.zaf", AssetHandle{2}, "{}");
        SaveAsset("scenes/broken.zaf", AssetHandle{3}, "[");
        ProjectConfig config;
        config.name = "Fixture";
        config.startScene = AssetHandle{1};
        Project(config, root / "project.yaml").Save();
    }
    void SaveAsset(const Path &path, AssetHandle handle, const std::string &data)
    {
        FileSystem::SaveText(root / "assets" / path, data);
        const auto metadata = CreateRef<FileAssetMetadata>(handle, AssetType::Scene, std::vector<AssetHandle>{}, path);
        FileSystem::SaveText(root / "assets" / (path.string() + ".meta"),
            CreateAssetMetadataSerializer(AssetType::Scene)->Serialize(metadata));
    }
    ~Fixture() { std::error_code error; std::filesystem::remove_all(root, error); }
};
}

TEST_CASE("Editor project session opens without creating an initial scene")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE_FALSE(session.HasProject());
    REQUIRE_FALSE(session.HasScene());
    REQUIRE(session.GetWorld() == nullptr);
    REQUIRE(session.OpenProject(fixture.root / "project.yaml"));
    REQUIRE(session.HasProject());
    REQUIRE_FALSE(session.HasScene());
    REQUIRE_FALSE(session.StartRuntime());
    REQUIRE(session.CloseProject());
    REQUIRE_FALSE(session.HasProject());
    REQUIRE(session.GetWorld() == nullptr);
}

TEST_CASE("Editor session preserves the current project and scene on invalid opens")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project.yaml"));
    REQUIRE(session.OpenScene(AssetHandle{1}));
    auto *world = session.GetWorld();
    REQUIRE_FALSE(session.OpenProject(fixture.root / "missing.yaml"));
    REQUIRE(session.GetWorld() == world);
    REQUIRE_FALSE(session.OpenScene(AssetHandle{3}));
    REQUIRE(session.GetWorld() == world);
    REQUIRE_FALSE(session.HasUnsavedChanges());
}

TEST_CASE("Editor session save discard and cancel protect scene replacement")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project.yaml"));
    REQUIRE(session.OpenScene(AssetHandle{1}));
    auto entity = session.GetWorld()->AllEntities().front();
    entity.GetComponent<TransformComponent>().position.x = 12;
    REQUIRE(session.HasUnsavedChanges());
    session.confirmUnsaved = [] { return UnsavedDecision::Cancel; };
    REQUIRE_FALSE(session.OpenScene(AssetHandle{2}));
    REQUIRE(session.GetWorld()->HasEntity(entity));
    REQUIRE_FALSE(session.CloseProject());
    session.confirmUnsaved = [] { return UnsavedDecision::Save; };
    REQUIRE(session.OpenScene(AssetHandle{2}));
    REQUIRE(session.OpenScene(AssetHandle{1}));
    auto restored = session.GetWorld()->AllEntities().front();
    REQUIRE(restored.GetComponent<TransformComponent>().position.x == 12);
    restored.GetComponent<TransformComponent>().position.x = 50;
    session.confirmUnsaved = [] { return UnsavedDecision::Discard; };
    REQUIRE(session.OpenScene(AssetHandle{2}));
    REQUIRE(session.OpenScene(AssetHandle{1}));
    REQUIRE(session.GetWorld()->AllEntities().front().GetComponent<TransformComponent>().position.x == 12);
}

TEST_CASE("Discarding changes on project close never writes the scene")
{
    Fixture fixture;
    const auto scenePath = fixture.root / "assets/scenes/main.zaf";
    const auto original = FileSystem::ReadText(scenePath);
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project.yaml"));
    REQUIRE(session.OpenScene(AssetHandle{1}));
    auto *world = session.GetWorld();
    world->AllEntities().front().GetComponent<TransformComponent>().position.x = 71;
    REQUIRE(session.HasUnsavedChanges());
    int closing = 0;
    session.beforeProjectClose = [&] { ++closing; };
    session.confirmUnsaved = [] { return UnsavedDecision::Cancel; };
    REQUIRE_FALSE(session.CloseProject());
    REQUIRE(closing == 0);
    REQUIRE(session.GetWorld() == world);
    REQUIRE(FileSystem::ReadText(scenePath) == original);
    session.confirmUnsaved = [] { return UnsavedDecision::Discard; };
    REQUIRE(session.CloseProject());
    REQUIRE(closing == 1);
    REQUIRE_FALSE(session.HasProject());
    REQUIRE(session.GetWorld() == nullptr);
    REQUIRE(FileSystem::ReadText(scenePath) == original);
}

TEST_CASE("Editor session runs one isolated world and rolls back a missing main camera")
{
    Fixture fixture;
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project.yaml"));
    REQUIRE(session.OpenScene(AssetHandle{1}));
    auto *editorWorld = session.GetWorld();
    REQUIRE(session.StartRuntime());
    REQUIRE(session.IsRunning());
    REQUIRE(session.GetWorld() != editorWorld);
    session.GetWorld()->AllEntities().front().GetComponent<TransformComponent>().position.x = 99;
    session.StopRuntime();
    REQUIRE(session.GetWorld() == editorWorld);
    REQUIRE_FALSE(session.HasUnsavedChanges());
    REQUIRE(session.OpenScene(AssetHandle{2}));
    REQUIRE_FALSE(session.StartRuntime());
    REQUIRE_FALSE(session.IsRunning());
    REQUIRE(session.HasScene());
}

TEST_CASE("Asset browser lists imported assets and stays within the project root")
{
    Fixture fixture;
    std::filesystem::create_directories(fixture.root / "assets/empty");
    FileSystem::SaveText(fixture.root / "assets/unimported.zaf", "{}");
    std::error_code error;
    std::filesystem::create_directory_symlink(fixture.root, fixture.root / "assets/outside", error);
#ifdef _WIN32
    if (error.value() == 1314) SKIP("Creating Windows symlinks requires Developer Mode or the symlink privilege");
#endif
    REQUIRE_FALSE(error);
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(fixture.root / "project.yaml"));
    std::vector<std::function<void()>> commands;
    AssetHandle opened{0};
    auto first = CreateWidget<AssetBrowserPanel>(session.GetProject()->GetAssetDirectory(),
        [&](AssetHandle handle) { opened = handle; },
        [&](std::function<void()> action) { commands.push_back(MoveTemp(action)); });
    auto second = CreateWidget<AssetBrowserPanel>(session.GetProject()->GetAssetDirectory());
    auto rows = first->GetList()->GetVisibleItems();
    REQUIRE(rows.size() == 2);
    REQUIRE(rows[0].name == "empty");
    REQUIRE(rows[1].name == "scenes");
    REQUIRE_FALSE(first->Navigate(".."));
    REQUIRE_FALSE(first->Navigate("outside"));
    REQUIRE_FALSE(first->Navigate(fixture.root));
    REQUIRE(first->GetDirectory().empty());
    // 单击只选中，双击延迟进入目录，不能在事件调用栈内销毁列表行。
    PointerEvent down(vec2(10), MouseButton::Left, {MouseButton::Left});
    first->GetList()->GetRows()[1]->OnMouseButtonDown({.size = vec2(100)}, down);
    REQUIRE(commands.empty());
    PointerEvent twice(vec2(10), MouseButton::Left, {MouseButton::Left}, 2);
    first->GetList()->GetRows()[1]->OnMouseButtonDown({.size = vec2(100)}, twice);
    REQUIRE(first->GetDirectory().empty());
    REQUIRE(commands.size() == 1);
    for (auto &command : std::exchange(commands, {})) command();
    REQUIRE(first->GetDirectory() == "scenes");
    REQUIRE(second->GetDirectory().empty());
    rows = first->GetList()->GetVisibleItems();
    REQUIRE(rows.size() == 3);
    REQUIRE(rows[0].name == "broken.zaf");
    REQUIRE(rows[1].name == "main.zaf");
    REQUIRE(rows[2].name == "other.zaf");
    first->GetList()->SelectItem(rows[1]);
    KeyEvent enter(KeyCode::Return, Scancode::Return, KeyModifier::None, false);
    REQUIRE(first->GetList()->OnKeyDown({}, enter).IsHandled());
    REQUIRE(static_cast<uint64>(opened) == 0);
    for (auto &command : std::exchange(commands, {})) command();
    REQUIRE(opened == AssetHandle{1});
    first->GoUp();
    REQUIRE(first->GetDirectory().empty());
    first->GoUp();
    REQUIRE(first->GetDirectory().empty());
}

TEST_CASE("Project preflight and failed saves do not discard the active document")
{
    Fixture current, invalid;
    FileSystem::SaveText(invalid.root / "assets/scenes/main.zaf.meta", "[");
    EditorProjectSession session({});
    REQUIRE(session.OpenProject(current.root / "project.yaml"));
    REQUIRE(session.OpenScene(AssetHandle{1}));
    auto *world = session.GetWorld();
    world->AllEntities().front().GetComponent<TransformComponent>().position.x = 23;
    REQUIRE_FALSE(session.OpenProject(invalid.root / "project.yaml"));
    REQUIRE(session.GetWorld() == world);
    REQUIRE(session.GetProject()->GetRootDirectory() == current.root);
    // 用目录占用目标文件名，确定性地模拟写入失败，不依赖执行测试的用户权限。
    std::filesystem::rename(current.root / "assets/scenes/main.zaf", current.root / "assets/scenes/main.backup");
    std::filesystem::create_directory(current.root / "assets/scenes/main.zaf");
    session.confirmUnsaved = [] { return UnsavedDecision::Save; };
    REQUIRE_FALSE(session.CloseProject());
    REQUIRE(session.GetWorld() == world);
    REQUIRE(session.HasUnsavedChanges());
    REQUIRE_FALSE(session.OpenScene(AssetHandle{2}));
    REQUIRE(session.GetWorld() == world);
}
