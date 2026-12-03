#pragma once
#include "Resource/AssetLoaders/AssetLoader.h"
#include "Resource/MaterialAsset.h"

namespace Zafkiel
{

class MaterialLoader final : public AssetLoader
{
  public:
    virtual Ref<Asset> Load(const Ref<FileAssetMetadata> &metadata, const Path &assetDirectory) override;
};

}
