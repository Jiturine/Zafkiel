#include <catch2/catch_test_macros.hpp>
#include "editor/Function/Scene/EditorSceneManager.h"
#include "editor/Resource/EditorAssetManager.h"
#include "Resource/SceneAsset.h"
#include "EngineReflGenerate.h"

using namespace Zafkiel;

namespace
{
struct EditorFixture
{
    Path root = std::filesystem::temp_directory_path() /
        ("zafkiel-editor-scenes-" + std::to_string(static_cast<uint64>(UUID{})));
    EditorFixture()
    {
        Reflection::RegisterEngine();
        std::filesystem::create_directories(root);
        EditorAssetManager::Init();
        EditorAssetManager::Instance().RegisterAssets(root);
        EditorSceneManager::Init();
    }
    ~EditorFixture()
    {
        EditorSceneManager::Destroy();
        EditorAssetManager::Destroy();
        std::error_code error;
        std::filesystem::remove_all(root, error);
    }
};
}

TEST_CASE("Editor saves scene hierarchy materials lights and main camera without changing its asset identity")
{
    EditorFixture fixture;
    auto &scenes = EditorSceneManager::Instance();
    auto &scene = scenes.AddScene(CreateScope<Scene>("{}"));
    auto &world = scene.GetWorld();
    const auto parent = world.SpawnEntity(TransformComponent{vec3(2, 3, 4)}, TagComponent{"Parent", ""});
    CameraComponent camera;
    camera.isMainCamera = true;
    camera.projectionType = CameraProjectionType::Perspective;
    auto child = world.SpawnEntity(TransformComponent{vec3(1, 0, 0)}, camera);
    REQUIRE(child.SetParent(parent, ReparentMode::KeepLocal));
    auto object = world.SpawnEntity(TransformComponent{}, MeshComponent{AssetHandle{101}}, MaterialComponent{AssetHandle{102}});
    world.SpawnEntity(TransformComponent{}, LightComponent{});
    REQUIRE(scenes.SaveScene("scenes/main.zaf"));
    const auto handle = scenes.GetEditorSceneHandle();
    REQUIRE(static_cast<uint64>(handle) != 0);
    const auto metadata = EditorAssetManager::Instance().GetAssetMetadata(handle);
    REQUIRE(metadata->dependencies == std::vector<AssetHandle>{AssetHandle{101}, AssetHandle{102}});
    object.GetComponent<TransformComponent>().position.x = 9;
    REQUIRE(scenes.SaveScene());
    REQUIRE(scenes.GetEditorSceneHandle() == handle);
    Scene *loaded = scenes.OpenScene(handle);
    REQUIRE(loaded);
    auto &restored = loaded->GetWorld();
    REQUIRE(restored.GetEntityByUUID(child.GetUUID()).GetParent().GetUUID() == parent.GetUUID());
    REQUIRE(restored.GetEntityByUUID(child.GetUUID()).GetComponent<CameraComponent>().isMainCamera);
    REQUIRE(restored.GetEntityByUUID(object.GetUUID()).GetComponent<TransformComponent>().position.x == 9);
    REQUIRE(restored.HasAny<LightComponent>());
}

TEST_CASE("Editor scene save rejects play mode and paths outside the project")
{
    EditorFixture fixture;
    auto &scenes = EditorSceneManager::Instance();
    scenes.AddScene(CreateScope<Scene>("{}"));
    REQUIRE_FALSE(scenes.SaveScene());
    REQUIRE_FALSE(scenes.SaveScene("../outside.zaf"));
    REQUIRE_FALSE(scenes.SaveScene("scene.txt"));
    REQUIRE(scenes.SaveScene("main.zaf"));
    const auto before = FileSystem::ReadText(fixture.root / "main.zaf");
    scenes.SetRuntimeScene(CreateScope<Scene>("{}"));
    REQUIRE_FALSE(scenes.SaveScene());
    REQUIRE(FileSystem::ReadText(fixture.root / "main.zaf") == before);
    scenes.ClearRuntimeScene();
    REQUIRE(scenes.SaveScene());
}
