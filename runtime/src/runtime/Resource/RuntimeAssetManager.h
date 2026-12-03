#pragma once

#include "Resource/FileAssetManager.h"

namespace Zafkiel
{

// Runtime 只加载已经导入的资源；不包含 Editor 的导入和文件写入功能。
class RuntimeAssetManager final : public FileAssetManager
{
  public:
    // 目录由宿主从 Project 获取，管理器不读取或修改项目设置。
    static bool Init(const Path &assetDirectory);
    static void Destroy();
    static RuntimeAssetManager &Instance() { return *instance; }

  private:
    inline static RuntimeAssetManager *instance = nullptr;
};

}
