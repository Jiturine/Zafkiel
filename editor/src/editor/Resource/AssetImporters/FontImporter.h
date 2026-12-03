#pragma once
#include "Resource/FileAssetMetadata.h"

namespace Zafkiel 
{

class FontImporter
{
  public:
    Ref<FileAssetMetadata> Import(const Path &assetPath);
};

}