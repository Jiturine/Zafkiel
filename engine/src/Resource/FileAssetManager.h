#pragma once

#include "Resource/AssetManager.h"
#include "Resource/FileAssetMetadata.h"

namespace Zafkiel
{

// 加载目录中已经导入的资源；供 Editor 和 Runtime 共用。
// 不生成 .meta，不修改资源文件，也不负责项目配置。
class FileAssetManager : public AssetManager
{
  public:
    ~FileAssetManager() override;

    Ref<Asset> GetAsset(AssetHandle handle) override;
    Ref<Asset> LoadAsset(AssetHandle handle) override;
    Ref<AssetMetadata> GetAssetMetadata(AssetHandle handle) override;
    bool IsAssetValid(AssetHandle handle) const override;
    bool IsAssetLoaded(AssetHandle handle) const override;

    // 目录由 Project 解析后传入；重新扫描会清除旧索引和管理器持有的资源缓存。
    bool RegisterAssets(const Path &assetDirectory);
    bool RegisterAsset(const Path &metadataPath);
    AssetHandle GetRegisteredAsset(const Path &assetPath) const;
    bool IsFileRegistered(const Path &assetPath) const;
    Path GetAssetPath(AssetHandle handle) const;
    const Path &GetAssetDirectory() const { return assetDirectory; }

  protected:
    std::unordered_map<AssetHandle, Ref<Asset>> loadedAssets;
    std::unordered_map<AssetHandle, Ref<FileAssetMetadata>> assetRegistry;
    std::unordered_map<std::string, AssetHandle> registeredFiles;

  private:
    Path NormalizeAssetPath(const Path &path) const;

    // 只读的加载上下文，不是可独立编辑、保存的 Project 设置。
    Path assetDirectory;
    std::unordered_set<AssetHandle> loadingDependencies;
};

}
