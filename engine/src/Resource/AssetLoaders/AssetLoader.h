#pragma once
#include "Resource/FileAssetMetadata.h"

namespace Zafkiel
{

class AssetLoader
{
  public:
    virtual ~AssetLoader() = default;
    virtual Ref<Asset> Load(const Ref<FileAssetMetadata> &metadata, const Path &assetDirectory) = 0;
};

}
