#pragma once
#include "Resource/AssetLoaders/AssetLoader.h"
#include "Resource/FileAssetMetadata.h"
#include "Resource/SceneAsset.h"


namespace Zafkiel
{
class SceneLoader final : public AssetLoader
{
  public:
    Ref<Asset> Load(const Ref<FileAssetMetadata> &sceneMetadata, const Path &assetDirectory) override;
};

}
