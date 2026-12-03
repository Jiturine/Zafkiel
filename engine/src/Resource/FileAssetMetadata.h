#pragma once

#include "Resource/Asset.h"
#include "Platform/Filesystem/Filesystem.h"

namespace Zafkiel
{

// 文件路径相对于资源根目录；Editor 和 Runtime 共用同一种磁盘元数据。
struct FileAssetMetadata final : public AssetMetadata
{
    FileAssetMetadata(AssetHandle handle, AssetType type, const std::vector<AssetHandle> &dependencies, const Path &assetPath)
        : AssetMetadata(handle, type, dependencies), filePath(assetPath) {}
    FileAssetMetadata(AssetHandle handle, AssetType type, const Path &assetPath)
        : AssetMetadata(handle, type), filePath(assetPath) {}
    Path filePath;
};

}
