#include "runtime/Function/Scene/RuntimeSceneManager.h"
#include "Resource/AssetManager.h"
#include "Resource/SceneAsset.h"
#include "Function/Scene/SceneCamera.h"

namespace Zafkiel
{

bool RuntimeSceneManager::Init()
{
    if (SceneManager::IsInitialized())
    {
        Log::Error("A scene manager is already initialized");
        return false;
    }
    instance = new RuntimeSceneManager;
    SceneManager::instancePtr = instance;
    return true;
}

void RuntimeSceneManager::Destroy()
{
    if (SceneManager::instancePtr == instance) SceneManager::instancePtr = nullptr;
    delete instance;
    instance = nullptr;
}

bool RuntimeSceneManager::OpenScene(AssetHandle handle, const Ref<ScriptContext> &context)
{
    if (scene)
    {
        Log::Error("Close the active runtime scene before opening another scene");
        return false;
    }
    auto asset = AssetManager::Instance().LoadAsset(handle);
    if (!asset || asset->GetAssetType() != AssetType::Scene)
    {
        Log::Error("Startup asset {} is not a loadable Scene", static_cast<uint64>(handle));
        return false;
    }
    try
    {
        scene = asset.As<SceneAsset>()->LoadScene(context);
        mainCameraEntity = UUID{0};
        return scene != nullptr;
    }
    catch (const YAML::Exception &error)
    {
        Log::Error("Cannot instantiate startup scene {}: {}", static_cast<uint64>(handle), error.what());
        return false;
    }
}

void RuntimeSceneManager::CloseScene()
{
    scene = nullptr;
    mainCameraEntity = UUID{0};
}

bool RuntimeSceneManager::UpdateMainCamera(Camera &camera, uint32 width, uint32 height)
{
    if (!scene) return false;
    const auto status = UpdateSceneMainCamera(scene->GetWorld(), camera, mainCameraEntity, width, height);
    if (status != MainCameraStatus::Ready) Log::Error("{}", DescribeMainCameraStatus(status));
    return status == MainCameraStatus::Ready;
}

}
