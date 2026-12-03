#include <catch2/catch_test_macros.hpp>
#include "runtime/Resource/RuntimeAssetManager.h"
#include "runtime/Function/Scene/RuntimeSceneManager.h"
#include "runtime/Function/Script/RuntimeScriptSession.h"
#include "Resource/SceneAsset.h"
#include "Resource/ModelAsset.h"
#include "Resource/MaterialAsset.h"
#include "Resource/Texture2DAsset.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"
#include "Core/Meta/Serializer/BinarySerializer.h"
#include "EngineReflGenerate.h"
#include <glm/gtc/packing.hpp>

using namespace Zafkiel;

namespace
{
struct AssetDirectory
{
    Path root = std::filesystem::temp_directory_path() /
        ("zafkiel-runtime-assets-" + std::to_string(static_cast<uint64>(UUID{})));

    AssetDirectory()
    {
        static const bool initialized = [] { Reflection::RegisterEngine(); return true; }();
        (void)initialized;
        std::filesystem::create_directories(root);
    }
    ~AssetDirectory()
    {
        // 仅移除本测试创建的唯一临时目录，不触碰项目资源。
        std::error_code error;
        std::filesystem::remove_all(root, error);
    }
    void Meta(const Path &path, AssetHandle handle, AssetType type = AssetType::Scene,
        const std::vector<AssetHandle> &dependencies = {})
    {
        const auto metadata = CreateRef<FileAssetMetadata>(handle, type, dependencies, path);
        if (type == AssetType::Material) metadata->detail.As<MaterialMetadata>().name = "Test material";
        if (type == AssetType::Texture2D) metadata->detail.As<Texture2DMetadata>().format = ImageFormat::RGB8;
        FileSystem::SaveText(root / (path.string() + ".meta"), CreateAssetMetadataSerializer(type)->Serialize(metadata));
    }
    void SceneFile(const Path &path, AssetHandle handle, const std::vector<AssetHandle> &dependencies = {})
    {
        FileSystem::SaveText(root / path, "{}");
        Meta(path, handle, AssetType::Scene, dependencies);
    }
};
}

TEST_CASE("Runtime assets scan metadata recursively without importing or writing files", "[runtime-assets]")
{
    AssetDirectory directory;
    directory.SceneFile("scenes/main.zaf", AssetHandle{1});
    FileSystem::SaveText(directory.root / "scenes/unregistered.zaf", "{}");
    const auto metadataBefore = FileSystem::ReadText(directory.root / "scenes/main.zaf.meta");
    RuntimeAssetManager manager;
    REQUIRE(manager.RegisterAssets(directory.root));
    REQUIRE(manager.IsAssetValid(AssetHandle{1}));
    REQUIRE_FALSE(manager.IsAssetLoaded(AssetHandle{1}));
    REQUIRE(manager.GetRegisteredAsset("scenes/main.zaf") == AssetHandle{1});
    REQUIRE(manager.GetRegisteredAsset("scenes/../scenes/main.zaf") == AssetHandle{1});
    REQUIRE(manager.GetRegisteredAsset(directory.root / "scenes/main.zaf") == AssetHandle{1});
    REQUIRE(manager.GetRegisteredAsset("scenes/unregistered.zaf") == AssetHandle{0});
    REQUIRE_FALSE(std::filesystem::exists(directory.root / "scenes/unregistered.zaf.meta"));
    REQUIRE(FileSystem::ReadText(directory.root / "scenes/main.zaf.meta") == metadataBefore);
    REQUIRE(manager.GetAssetPath(AssetHandle{1}) == directory.root / "scenes/main.zaf");
    const auto metadata = manager.GetAssetMetadata(AssetHandle{1}).As<FileAssetMetadata>();
    REQUIRE(metadata->type == AssetType::Scene);
    REQUIRE(metadata->filePath == Path("scenes/main.zaf"));
}

TEST_CASE("Runtime scene assets resolve by handle and instantiate a World", "[runtime-assets]")
{
    AssetDirectory directory;
    Scene source("{}");
    auto entity = source.GetWorld().SpawnEntity(TransformComponent{vec3(1, 2, 3)}, CameraComponent{});
    FileSystem::SaveText(directory.root / "main.zaf", source.Serialize());
    directory.Meta("main.zaf", AssetHandle{10});
    RuntimeAssetManager manager;
    REQUIRE(manager.RegisterAssets(directory.root));
    const auto asset = manager.GetAsset(AssetHandle{10}).As<SceneAsset>();
    REQUIRE(asset);
    REQUIRE(manager.IsAssetLoaded(AssetHandle{10}));
    REQUIRE(manager.GetAsset(AssetHandle{10}).get() == asset.get());
    const auto scene = asset->LoadScene();
    const auto restored = scene->GetWorld().GetEntityByUUID(entity.GetUUID());
    REQUIRE(restored);
    REQUIRE(restored.HasComponent<CameraComponent>());
    REQUIRE(restored.GetComponent<TransformComponent>().position == vec3(1, 2, 3));
}

TEST_CASE("Runtime lazy and eager loading share scene material and texture loaders", "[runtime-assets]")
{
    AssetDirectory directory;
    directory.SceneFile("main.zaf", AssetHandle{1}, {AssetHandle{2}});
    FileSystem::SaveText(directory.root / "test.mat",
        "ShaderFamily: PBR\nParameters:\n  albedo:\n    Type: SampledImage\n    Value: 3\n");
    directory.Meta("test.mat", AssetHandle{2}, AssetType::Material, {AssetHandle{3}});
    FileSystem::SaveBytes(directory.root / "test.ppm",
        {'P', '6', '\n', '1', ' ', '1', '\n', '2', '5', '5', '\n', 12, 34, 56});
    directory.Meta("test.ppm", AssetHandle{3}, AssetType::Texture2D);
    RuntimeAssetManager manager;
    REQUIRE(manager.RegisterAssets(directory.root));
    REQUIRE(manager.GetAsset(AssetHandle{1}));
    REQUIRE_FALSE(manager.IsAssetLoaded(AssetHandle{2}));
    REQUIRE_FALSE(manager.IsAssetLoaded(AssetHandle{3}));
    REQUIRE(manager.LoadAsset(AssetHandle{1}));
    const auto material = manager.GetAsset(AssetHandle{2}).As<MaterialAsset>();
    REQUIRE(material->GetName() == "Test material");
    REQUIRE(material->GetParameters().at("albedo").assetHandle == AssetHandle{3});
    const auto texture = manager.GetAsset(AssetHandle{3}).As<Texture2DAsset>();
    REQUIRE(texture->GetWidth() == 1);
    REQUIRE(texture->GetHeight() == 1);
    REQUIRE(texture->GetBuffer().Size<uint8>() == 3);
    REQUIRE(texture->GetBuffer().Data<uint8>()[0] == 12);
    REQUIRE(texture->GetBuffer().Data<uint8>()[1] == 34);
    REQUIRE(texture->GetBuffer().Data<uint8>()[2] == 56);
}

TEST_CASE("Runtime model and mesh loading preserves transforms and vertex layout", "[runtime-assets]")
{
    AssetDirectory directory;
    std::vector<MeshVertex> vertices(3);
    vertices[0].position = vec3(-1, 0, 0);
    vertices[1].position = vec3(1, 0, 0);
    vertices[2].position = vec3(0, 1, 0);
    vertices[2].texCoords3 = vec2(0.25f, 0.75f);
    const std::vector<uint32> indices{0, 1, 2};
    BinarySerializer mesh;
    mesh.BeginMap().Key("Vertices");
    mesh.WritePack(vertices.data(), vertices.size() * sizeof(MeshVertex));
    mesh.Key("Indices");
    mesh.WritePack(indices.data(), indices.size() * sizeof(uint32));
    mesh.EndMap();
    FileSystem::SaveBytes(directory.root / "triangle.mesh", mesh.GetOutput());
    directory.Meta("triangle.mesh", AssetHandle{2}, AssetType::Mesh);

    YamlSerializer model;
    model.BeginMap().Key("Root").BeginMap();
    model.Key("Name").Value(std::string("Triangle"));
    model.Key("LocalTransform").Value(mat4(glm::translate(mat4(1), glm::vec3(4, 5, 6))));
    model.Key("Meshes").BeginSeq().BeginMap();
    model.Key("MeshHandle").Value(AssetHandle{2}).Key("MaterialHandle").Value(AssetHandle{0});
    model.EndMap().EndSeq().Key("Children").BeginSeq().EndSeq().EndMap().EndMap();
    FileSystem::SaveText(directory.root / "triangle.model", model.c_str());
    directory.Meta("triangle.model", AssetHandle{1}, AssetType::Model, {AssetHandle{2}});

    RuntimeAssetManager manager;
    REQUIRE(manager.RegisterAssets(directory.root));
    const auto loadedModel = manager.LoadAsset(AssetHandle{1}).As<ModelAsset>();
    REQUIRE(loadedModel);
    REQUIRE(loadedModel->GetRootNode().name == "Triangle");
    REQUIRE(vec3(loadedModel->GetRootNode().localTransform[3]) == vec3(4, 5, 6));
    const auto loadedMesh = manager.GetAsset(AssetHandle{2}).As<MeshAsset>();
    REQUIRE(loadedMesh->GetIndices() == indices);
    REQUIRE(loadedMesh->GetVertices()[2].texCoords3 == vertices[2].texCoords3);
    REQUIRE(loadedMesh->GetBoundsMin() == glm::vec3(-1, 0, 0));
}

TEST_CASE("Runtime asset rescan removes stale handles and switches project directories", "[runtime-assets]")
{
    AssetDirectory first, second;
    first.SceneFile("main.zaf", AssetHandle{1});
    second.SceneFile("main.zaf", AssetHandle{2});
    RuntimeAssetManager manager;
    REQUIRE(manager.RegisterAssets(first.root));
    const auto retained = manager.GetAsset(AssetHandle{1});
    REQUIRE(manager.RegisterAssets(second.root));
    REQUIRE_FALSE(manager.IsAssetValid(AssetHandle{1}));
    REQUIRE_FALSE(manager.IsAssetLoaded(AssetHandle{1}));
    REQUIRE(retained);
    REQUIRE(manager.GetRegisteredAsset("main.zaf") == AssetHandle{2});
    std::filesystem::remove(second.root / "main.zaf.meta");
    REQUIRE(manager.RegisterAssets(second.root));
    REQUIRE_FALSE(manager.IsAssetValid(AssetHandle{2}));
    REQUIRE_FALSE(manager.RegisterAssets(second.root / "missing"));
    REQUIRE(manager.GetAssetDirectory().empty());
}

TEST_CASE("Runtime asset loading rejects missing dependencies and cycles without recursion overflow", "[runtime-assets]")
{
    AssetDirectory directory;
    SECTION("missing dependency")
    {
        directory.SceneFile("main.zaf", AssetHandle{1}, {AssetHandle{2}});
    }
    SECTION("cyclic dependency")
    {
        directory.SceneFile("main.zaf", AssetHandle{1}, {AssetHandle{2}});
        directory.SceneFile("other.zaf", AssetHandle{2}, {AssetHandle{1}});
    }
    RuntimeAssetManager manager;
    REQUIRE(manager.RegisterAssets(directory.root));
    REQUIRE_FALSE(manager.LoadAsset(AssetHandle{1}));
    REQUIRE_FALSE(manager.IsAssetLoaded(AssetHandle{1}));
    REQUIRE_FALSE(manager.LoadAsset(AssetHandle{1}));
    REQUIRE_FALSE(manager.GetAsset(AssetHandle{99}));
}

TEST_CASE("Runtime asset registration rejects duplicate handles and malformed metadata", "[runtime-assets]")
{
    AssetDirectory directory;
    directory.SceneFile("a.zaf", AssetHandle{1});
    SECTION("duplicate UUID") { directory.SceneFile("b.zaf", AssetHandle{1}); }
    SECTION("orphan metadata") { directory.Meta("missing.zaf", AssetHandle{2}); }
    SECTION("zero handle") { directory.SceneFile("b.zaf", AssetHandle{0}); }
    SECTION("invalid YAML")
    {
        FileSystem::SaveText(directory.root / "bad.zaf", "{}");
        FileSystem::SaveText(directory.root / "bad.zaf.meta", "Type: [");
    }
    SECTION("invalid number")
    {
        FileSystem::SaveText(directory.root / "bad.zaf", "{}");
        FileSystem::SaveText(directory.root / "bad.zaf.meta", "Type: Scene\nAssetHandle: bad\nDependencies: []");
    }
    SECTION("unknown type")
    {
        FileSystem::SaveText(directory.root / "bad.zaf", "{}");
        FileSystem::SaveText(directory.root / "bad.zaf.meta", "Type: Unknown\nAssetHandle: 2\nDependencies: []");
    }
    RuntimeAssetManager manager;
    REQUIRE_FALSE(manager.RegisterAssets(directory.root));
    REQUIRE(manager.GetRegisteredAsset("a.zaf") == AssetHandle{1});
    REQUIRE(manager.GetAssetPath(AssetHandle{1}) == directory.root / "a.zaf");
    REQUIRE_FALSE(manager.RegisterAsset("../outside.zaf.meta"));
}

TEST_CASE("Runtime resource loading failures are not cached as successful assets", "[runtime-assets]")
{
    AssetDirectory directory;
    SECTION("malformed scene") { FileSystem::SaveText(directory.root / "bad", "["); directory.Meta("bad", AssetHandle{1}); }
    SECTION("empty scene") { FileSystem::SaveText(directory.root / "bad", ""); directory.Meta("bad", AssetHandle{1}); }
    SECTION("truncated mesh") { FileSystem::SaveBytes(directory.root / "bad", {0x16, 0x13, 0xff}); directory.Meta("bad", AssetHandle{1}, AssetType::Mesh); }
    SECTION("invalid image") { FileSystem::SaveText(directory.root / "bad", "invalid image"); directory.Meta("bad", AssetHandle{1}, AssetType::Texture2D); }
    SECTION("font loader is not implemented") { FileSystem::SaveText(directory.root / "bad", "not a font"); directory.Meta("bad", AssetHandle{1}, AssetType::Font); }
    RuntimeAssetManager manager;
    REQUIRE(manager.RegisterAssets(directory.root));
    REQUIRE_FALSE(manager.GetAsset(AssetHandle{1}));
    REQUIRE_FALSE(manager.IsAssetLoaded(AssetHandle{1}));
}

TEST_CASE("Runtime asset manager singleton installs and releases the common asset interface", "[runtime-assets]")
{
    AssetDirectory directory;
    directory.SceneFile("main.zaf", AssetHandle{1});
    // 即使 REQUIRE 提前退出，也要恢复进程级的资源管理器。
    struct Cleanup { ~Cleanup() { RuntimeAssetManager::Destroy(); } } cleanup;
    REQUIRE(RuntimeAssetManager::Init(directory.root));
    REQUIRE(&AssetManager::Instance() == &RuntimeAssetManager::Instance());
    REQUIRE_FALSE(RuntimeAssetManager::Init(directory.root));
    REQUIRE(AssetManager::Instance().GetAsset(AssetHandle{1}));
    RuntimeAssetManager::Destroy();
    REQUIRE_FALSE(RuntimeAssetManager::Init(directory.root / "missing"));
    REQUIRE(RuntimeAssetManager::Init(directory.root));
}

TEST_CASE("Runtime texture data matches byte BGR and floating point formats", "[runtime-assets]")
{
    AssetDirectory directory;
    FileSystem::SaveBytes(directory.root / "test.ppm",
        {'P', '6', '\n', '1', ' ', '1', '\n', '2', '5', '5', '\n', 255, 0, 0});
    ImageFormat format = ImageFormat::BGR8;
    SECTION("BGR bytes") { format = ImageFormat::BGR8; }
    SECTION("32 bit float") { format = ImageFormat::RGB32F; }
    SECTION("16 bit float") { format = ImageFormat::RGB16F; }
    const auto metadata = CreateRef<FileAssetMetadata>(AssetHandle{1}, AssetType::Texture2D, Path("test.ppm"));
    metadata->detail.As<Texture2DMetadata>().format = format;
    FileSystem::SaveText(directory.root / "test.ppm.meta", CreateAssetMetadataSerializer(AssetType::Texture2D)->Serialize(metadata));
    RuntimeAssetManager manager;
    REQUIRE(manager.RegisterAssets(directory.root));
    const auto texture = manager.GetAsset(AssetHandle{1}).As<Texture2DAsset>();
    REQUIRE(texture);
    REQUIRE(texture->GetFormat() == format);
    REQUIRE(texture->GetBuffer().Size<uint8>() == ImageFormatToBytes(format));
    if (format == ImageFormat::BGR8)
    {
        REQUIRE(texture->GetBuffer().Data<uint8>()[0] == 0);
        REQUIRE(texture->GetBuffer().Data<uint8>()[2] == 255);
    }
    else if (format == ImageFormat::RGB32F)
    {
        REQUIRE(texture->GetBuffer().Data<float>()[0] == 1.0f);
        REQUIRE(texture->GetBuffer().Data<float>()[1] == 0.0f);
    }
    else
    {
        REQUIRE(glm::unpackHalf1x16(texture->GetBuffer().Data<uint16>()[0]) == 1.0f);
        REQUIRE(glm::unpackHalf1x16(texture->GetBuffer().Data<uint16>()[1]) == 0.0f);
    }
}

TEST_CASE("Runtime metadata refresh invalidates old cached assets without invalidating retained references", "[runtime-assets]")
{
    AssetDirectory directory;
    directory.SceneFile("main.zaf", AssetHandle{1});
    RuntimeAssetManager manager;
    REQUIRE(manager.RegisterAssets(directory.root));
    const auto old = manager.GetAsset(AssetHandle{1});
    directory.Meta("main.zaf", AssetHandle{2});
    REQUIRE(manager.RegisterAsset("main.zaf.meta"));
    REQUIRE_FALSE(manager.IsAssetValid(AssetHandle{1}));
    REQUIRE_FALSE(manager.IsAssetLoaded(AssetHandle{1}));
    REQUIRE(old->handle == AssetHandle{1});
    REQUIRE(manager.GetRegisteredAsset("main.zaf") == AssetHandle{2});
    REQUIRE(manager.GetAsset(AssetHandle{2}));
    std::filesystem::remove(directory.root / "main.zaf");
    // 已缓存资源仍然可用；重新扫描会移除缓存并发现孤立的 .meta。
    REQUIRE(manager.GetAsset(AssetHandle{2}));
    REQUIRE_FALSE(manager.RegisterAssets(directory.root));
    REQUIRE_FALSE(manager.IsAssetValid(AssetHandle{2}));
}

TEST_CASE("Runtime main camera selection follows hierarchy and preserves camera identity", "[runtime-assets]")
{
    AssetDirectory directory;
    directory.SceneFile("main.zaf", AssetHandle{1});
    struct Cleanup
    {
        ~Cleanup() { RuntimeSceneManager::Destroy(); RuntimeAssetManager::Destroy(); }
    } cleanup;
    REQUIRE(RuntimeAssetManager::Init(directory.root));
    REQUIRE(RuntimeSceneManager::Init());
    auto &scenes = RuntimeSceneManager::Instance();
    REQUIRE(scenes.OpenScene(AssetHandle{1}));
    REQUIRE(&SceneManager::Instance() == &scenes);
    Camera camera;
    const auto identity = camera.GetID();
    REQUIRE_FALSE(scenes.UpdateMainCamera(camera, 800, 600));
    auto &world = scenes.GetActiveScene().GetWorld();
    auto parent = world.SpawnEntity(TransformComponent{vec3(5, 0, 0)});
    CameraComponent component;
    component.isMainCamera = true;
    component.projectionType = CameraProjectionType::Perspective;
    auto selected = world.SpawnEntity(TransformComponent{vec3(0, 2, 3)}, component);
    REQUIRE(selected.SetParent(parent, ReparentMode::KeepLocal));
    REQUIRE(scenes.UpdateMainCamera(camera, 800, 600));
    REQUIRE(camera.GetPosition() == vec3(5, 2, 3));
    REQUIRE(camera.GetCutRevision() == 1);
    parent.GetComponent<TransformComponent>().position.x += 1;
    REQUIRE(scenes.UpdateMainCamera(camera, 0, 0));
    REQUIRE(camera.GetPosition() == vec3(6, 2, 3));
    REQUIRE(camera.GetID() == identity);
    REQUIRE(camera.GetCutRevision() == 1);
    auto second = world.SpawnEntity(TransformComponent{}, component);
    REQUIRE_FALSE(scenes.UpdateMainCamera(camera, 800, 600));
    selected.GetComponent<CameraComponent>().isMainCamera = false;
    REQUIRE(scenes.UpdateMainCamera(camera, 800, 600));
    REQUIRE(camera.GetCutRevision() == 2);
    second.GetComponent<CameraComponent>().perspectiveNear = 0;
    REQUIRE_FALSE(scenes.UpdateMainCamera(camera, 800, 600));
    scenes.CloseScene();
    REQUIRE_FALSE(scenes.HasScene());
}

TEST_CASE("Runtime supports projects without scripts and rejects unavailable scene script classes", "[runtime-assets]")
{
    AssetDirectory directory;
    directory.SceneFile("main.zaf", AssetHandle{1});
    FileSystem::SaveText(directory.root / "scripted.zaf",
        "1:\n  Scripts:\n    MissingClass: {}\n");
    directory.Meta("scripted.zaf", AssetHandle{2});
    struct Cleanup
    {
        ~Cleanup() { RuntimeSceneManager::Destroy(); RuntimeAssetManager::Destroy(); }
    } cleanup;
    REQUIRE(RuntimeAssetManager::Init(directory.root));
    REQUIRE(RuntimeSceneManager::Init());
    ProjectConfig config;
    config.name = "No scripts";
    const Project project(config, directory.root / "project.yaml");
    RuntimeScriptSession session(RuntimeSceneManager::Instance());
    REQUIRE(session.Initialize(project, "unused-core.dll"));
    REQUIRE(session.Start(AssetHandle{1}));
    REQUIRE(session.IsRunning());
    session.Update(0.1f);
    session.Stop();
    REQUIRE_FALSE(session.IsRunning());
    REQUIRE_FALSE(RuntimeSceneManager::Instance().HasScene());
    REQUIRE_FALSE(session.Start(AssetHandle{2}));
    REQUIRE_FALSE(RuntimeSceneManager::Instance().HasScene());
}
