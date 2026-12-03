#pragma once
#include "Resource/FileAssetMetadata.h"

namespace Zafkiel 
{

class MaterialImporter
{
  public:
    Ref<FileAssetMetadata> Import(const Path &assetPath)
    {
        AssetHandle materialHandle;
        auto materialMetadata = CreateRef<FileAssetMetadata>(materialHandle, AssetType::Material, assetPath);
        return materialMetadata;
    }
};

}