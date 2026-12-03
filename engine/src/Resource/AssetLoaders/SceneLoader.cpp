#include "Resource/AssetLoaders/SceneLoader.h"
#include "Platform/Filesystem/Filesystem.h"

namespace Zafkiel
{
Ref<Asset> SceneLoader::Load(const Ref<FileAssetMetadata> &sceneMetadata, const Path &assetDirectory)
{
    const std::string sceneData = FileSystem::ReadText(assetDirectory / sceneMetadata->filePath);
    // SceneAsset 暂存序列化文本，但读取阶段仍要拒绝空文件和非法 YAML。
    if (sceneData.empty() || !YamlDeserializer(sceneData).IsMap())
    {
        Log::Error("Invalid scene asset: {}", sceneMetadata->filePath.string());
        return nullptr;
    }
    Ref<SceneAsset> sceneAsset = CreateRef<SceneAsset>(sceneMetadata->handle, sceneData);
    return sceneAsset;
}

}
