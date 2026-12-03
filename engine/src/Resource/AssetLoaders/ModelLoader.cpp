#include "Resource/AssetLoaders/ModelLoader.h"
#include "Platform/Filesystem/Filesystem.h"
#include "Core/Meta/Serializer/YamlSerializer.h"

namespace Zafkiel
{

Ref<Asset> ModelLoader::Load(const Ref<FileAssetMetadata> &metadata, const Path &assetDirectory)
{
    std::string modelStr = FileSystem::ReadText(assetDirectory / metadata->filePath);
    const YamlDeserializer data(modelStr);
    if (!data.IsMap() || !data["Root"].IsMap())
    {
        Log::Error("Invalid model asset: {}", metadata->filePath.string());
        return nullptr;
    }
    Ref<ModelAsset> modelAsset = CreateRef<ModelAsset>(metadata->handle, modelStr);
    return modelAsset;
}

}
