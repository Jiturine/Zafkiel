#pragma once
#include "Resource/FileAssetMetadata.h"

namespace Zafkiel 
{

class MeshImporter
{
  public:
    Ref<FileAssetMetadata> Import(const Path &assetPath)
    {
        AssetHandle meshHandle;
        auto meshMetadata = CreateRef<FileAssetMetadata>(meshHandle, AssetType::Mesh, assetPath);
        return meshMetadata;
    }
};

}