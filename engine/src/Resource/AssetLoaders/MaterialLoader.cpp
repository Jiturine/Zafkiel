#include "Core/Meta/Serializer/YamlSerializer.h"
#include "Resource/AssetLoaders/MaterialLoader.h"
#include "Platform/Filesystem/Filesystem.h"

namespace Zafkiel
{

Ref<Asset> MaterialLoader::Load(const Ref<FileAssetMetadata> &materialMetadata, const Path &assetDirectory)
{
    std::string str = FileSystem::ReadText(assetDirectory / materialMetadata->filePath);
    const YamlDeserializer data(str);
    if (!data.IsMap() || !data["ShaderFamily"].IsScalar() || !data["Parameters"].IsMap())
    {
        Log::Error("Invalid material asset: {}", materialMetadata->filePath.string());
        return nullptr;
    }
    auto materialAsset = CreateRef<MaterialAsset>(materialMetadata->handle, materialMetadata->detail.As<MaterialMetadata>().name, str);
    return materialAsset;
}

}
