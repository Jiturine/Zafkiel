#pragma once
#include "Resource/AssetLoaders/AssetLoader.h"
#include "Resource/FileAssetMetadata.h"

namespace Zafkiel
{

class FontLoader final : public AssetLoader
{
  public:
    virtual Ref<Asset> Load(const Ref<FileAssetMetadata> &textureMetadata, const Path &assetDirectory) override;
};

}
