#include "Resource/AssetLoaders/FontLoader.h"
#include "Platform/Filesystem/Filesystem.h"
#include "Resource/FontAsset.h"

namespace Zafkiel
{

Ref<Asset> FontLoader::Load(const Ref<FileAssetMetadata> &fontMetadata, const Path &assetDirectory)
{
    // 原实现只返回空 FontAsset，字形和图集均未加载；暂不伪造成功结果。
    Log::Error("Font asset loading is not implemented: {}", fontMetadata->filePath.string());
    return nullptr;
}

}
