#pragma once
#include "Resource/AssetLoaders/AssetLoader.h"
#include "Resource/FileAssetMetadata.h"
#include "Resource/Texture2DAsset.h"

namespace Zafkiel
{

class Texture2DLoader final : public AssetLoader
{
  public:
    Ref<Asset> Load(const Ref<FileAssetMetadata> &textureMetadata, const Path &assetDirectory) override;
};

}
