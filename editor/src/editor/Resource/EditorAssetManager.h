#pragma once

#include "Resource/FileAssetManager.h"
#include "Resource/MaterialAsset.h"

namespace Zafkiel
{

// 目录扫描、缓存和读取复用 Engine；这里只增加资源导入能力。
class EditorAssetManager final : public FileAssetManager
{
  public:
    static void Init()
    {
        if (AssetManager::instancePtr)
        {
            Log::Error("An asset manager is already initialized");
            return;
        }
        instance = new EditorAssetManager;
        AssetManager::instancePtr = instance;
    }
    static void Destroy()
    {
        delete instance;
        instance = nullptr;
    }
    static EditorAssetManager &Instance() { return *instance; }

    // 候选项目先离线建立索引，提交切换时才安装到全局接口。
    static void Install(Scope<EditorAssetManager> prepared)
    {
        assert(!AssetManager::instancePtr && !instance);
        instance = prepared.release();
        AssetManager::instancePtr = instance;
    }

    AssetHandle GetOrCreateAssetHandle(const Path &assetPath) const;
    AssetHandle ImportAsset(const Path &assetPath);
    AssetHandle ImportMaterial(const Path &path);
    AssetHandle ImportModel(const Path &path, ShaderFamily shaderFamily = ShaderFamily::BlinnPhong);
    // 从任意来源文件转换到资产目录；外部纹理也复制进生成目录，不依赖原模型路径。
    AssetHandle ImportModelFile(const Path &source, const Path &destination, ShaderFamily shaderFamily = ShaderFamily::PBR);
    AssetHandle ImportMesh(const Path &path);
    AssetHandle ImportFont(const Path &path);
    AssetHandle ImportTexture2D(const Path &path, ImageFormat format = ImageFormat::RGBA8);
    AssetHandle ImportScene(const Path &path);

  private:
    inline static EditorAssetManager *instance = nullptr;
};

}
