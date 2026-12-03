#include "runtime/Resource/RuntimeAssetManager.h"

namespace Zafkiel
{

bool RuntimeAssetManager::Init(const Path &assetDirectory)
{
    if (AssetManager::instancePtr)
    {
        Log::Error("An asset manager is already initialized");
        return false;
    }
    auto manager = CreateScope<RuntimeAssetManager>();
    if (!manager->RegisterAssets(assetDirectory)) return false;
    instance = manager.release();
    AssetManager::instancePtr = instance;
    return true;
}

void RuntimeAssetManager::Destroy()
{
    delete instance;
    instance = nullptr;
}

}
