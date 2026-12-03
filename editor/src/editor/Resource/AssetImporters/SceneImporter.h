#pragma once
#include "Resource/FileAssetMetadata.h"

namespace Zafkiel 
{

class SceneImporter
{
  public:
    Ref<FileAssetMetadata> Import(const Path &assetPath)
    {
        AssetHandle handle;
        auto metadata = CreateRef<FileAssetMetadata>(handle, AssetType::Scene, assetPath);
        return metadata; 
    }
};

}