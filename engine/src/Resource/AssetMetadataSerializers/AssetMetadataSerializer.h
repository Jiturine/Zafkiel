#pragma once
#include "Resource/FileAssetMetadata.h"

namespace Zafkiel
{

class AssetMetadataSerializer
{
  public:
    virtual ~AssetMetadataSerializer() = default;
    virtual Ref<FileAssetMetadata> Deserialize(const IDeserializer &data, const Path &assetPath) = 0;
    virtual std::string Serialize(const Ref<FileAssetMetadata> &metadata) = 0;

};

Scope<AssetMetadataSerializer> CreateAssetMetadataSerializer(AssetType type);

}
