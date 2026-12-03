#include "editor/Function/Scene/EditorSceneManager.h"
#include "editor/Resource/EditorAssetManager.h"
#include "Resource/SceneAsset.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"

namespace Zafkiel 
{
bool EditorSceneManager::RebuildEditorScenes(const Ref<ScriptContext> &context)
{
    if (runtimeScene)
    {
        Log::Error("Cannot rebuild editor scenes while a runtime scene is active");
        return false;
    }
    std::vector<std::string> snapshots;
    snapshots.reserve(scenes.size());
    for (const auto &scene : scenes) snapshots.push_back(scene->Serialize());
    // No instance from any editor World may survive unloading its Mono domain.
    for (const auto &scene : scenes) scene->GetWorld().GetScriptSystem().Clear();
    scriptContext = context;
    for (size_t i=0; i<scenes.size(); ++i)
        scenes[i] = CreateScope<Scene>(snapshots[i], scriptContext);
    return true;
}

Scene *EditorSceneManager::OpenScene(AssetHandle handle)
{
    auto asset = EditorAssetManager::Instance().GetAsset(handle);
    if (!asset || asset->GetAssetType() != AssetType::Scene) return nullptr;
    try
    {
        auto scene = asset.As<SceneAsset>()->LoadScene(scriptContext);
        return scene ? &AddScene(MoveTemp(scene), handle) : nullptr;
    }
    catch (const YAML::Exception &error)
    {
        Log::Error("Cannot open scene {}: {}", static_cast<uint64>(handle), error.what());
        return nullptr;
    }
}

Scene &EditorSceneManager::AddScene(Scope<Scene> scene, AssetHandle handle)
{
    scenes.push_back(MoveTemp(scene));
    sceneHandles.push_back(handle);
    activeSceneIndex = scenes.size() - 1;
    return *scenes.back().get();
}

bool EditorSceneManager::SaveScene(const Path &path)
{
    if (runtimeScene || activeSceneIndex < 0)
    {
        Log::Error("Cannot save a play-mode scene or an unopened scene");
        return false;
    }
    auto &assets = EditorAssetManager::Instance();
    const Path target = path.empty() ? assets.GetAssetPath(GetEditorSceneHandle())
        : Path(assets.GetAssetDirectory() / path);
    std::error_code error;
    const auto absolute = std::filesystem::weakly_canonical(target, error);
    const Path relative = absolute.lexically_relative(assets.GetAssetDirectory());
    if (target.empty() || error || relative.empty() || *relative.begin() == ".." || relative.extension() != ".zaf")
    {
        Log::Error("Scene save path must be a .zaf file inside the project assets: {}", target.string());
        return false;
    }
    auto handle = assets.GetRegisteredAsset(relative);
    if (static_cast<uint64>(handle) != 0 && assets.GetAssetMetadata(handle)->type != AssetType::Scene)
        return false;
    if (!FileSystem::SaveTextAtomic(absolute, GetEditorScene().Serialize())) return false;
    if (static_cast<uint64>(handle) == 0) handle = AssetHandle{};
    std::vector<AssetHandle> dependencies;
    auto add = [&](AssetHandle dependency) {
        if (static_cast<uint64>(dependency) != 0) dependencies.push_back(dependency);
    };
    auto &world = GetEditorScene().GetWorld();
    world.Each<MeshComponent>([&](Entity, MeshComponent &mesh) { add(mesh.mesh); });
    world.Each<MaterialComponent>([&](Entity, MaterialComponent &material) { add(material.material); });
    world.Each<SpriteRendererComponent>([&](Entity, SpriteRendererComponent &sprite) { add(sprite.texture); });
    std::ranges::sort(dependencies);
    dependencies.erase(std::unique(dependencies.begin(), dependencies.end()), dependencies.end());
    const auto metadata = CreateRef<FileAssetMetadata>(handle, AssetType::Scene, dependencies, relative);
    const auto serializer = CreateAssetMetadataSerializer(AssetType::Scene);
    if (!FileSystem::SaveTextAtomic(absolute.string() + ".meta", serializer->Serialize(metadata))) return false;
    if (!assets.RegisterAsset(relative.string() + ".meta")) return false;
    sceneHandles[activeSceneIndex] = handle;
    Log::Info("Scene saved: {} (asset {})", absolute.string(), static_cast<uint64>(handle));
    return true;
}

}
