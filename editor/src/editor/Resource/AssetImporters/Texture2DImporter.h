#pragma once
#include "Resource/FileAssetMetadata.h"

namespace Zafkiel 
{

class Texture2DImporter final
{
  public:
    Ref<FileAssetMetadata> Import(const Path &assetPath, ImageFormat format)
    {
        AssetHandle handle;
        auto metadata = CreateRef<FileAssetMetadata>(handle, AssetType::Texture2D, assetPath);
        metadata->detail.As<Texture2DMetadata>().format = format;
        return metadata;
    }
};

}