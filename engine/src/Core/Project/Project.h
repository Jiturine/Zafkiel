#pragma once
#include "Platform/Filesystem/Filesystem.h"
#include "Resource/Asset.h"

namespace Zafkiel
{

struct [[refl]] ProjectConfig
{
    std::string name;
    AssetHandle startScene = AssetHandle{0};
    Path assetDirectory = "assets";
    Path libraryDirectory = "library";
    // 为空表示没有游戏脚本；程序集在编辑或构建阶段生成，Runtime 不编译源码。
    Path scriptAssembly;
    uint32 windowWidth = 1280;
    uint32 windowHeight = 720;
    std::string graphicsAPI = "Vulkan";
};

class Project : public RefCounted
{
  public:
    Project(const ProjectConfig &config, const Path &configPath);
    static Ref<Project> Load(const Path &configPath);
    bool Save() const;

    std::string GetName() const { return config.name; }
    Path GetAssetDirectory() const { return ResolvePath(config.assetDirectory); }
    Path GetLibraryDirectory() const { return ResolvePath(config.libraryDirectory); }
    Path GetScriptAssembly() const { return ResolvePath(config.scriptAssembly); }
    AssetHandle GetStartScene() const { return config.startScene; }
    void SetStartScene(AssetHandle scene) { config.startScene = scene; }
    const ProjectConfig &GetConfig() const { return config; }
    const Path &GetConfigPath() const { return configPath; }
    Path GetRootDirectory() const { return configPath.parent_path(); }
    Path ResolvePath(const Path &path) const;

  private:
    ProjectConfig config;
    Path configPath;
};

template <>
struct Serialization<ProjectConfig>
{
    static constexpr bool has_serialize = true;
    static void Serialize(const AnyRef instance, AnyRef context, ISerializer &out);
    static void Deserialize(AnyRef instance, AnyRef context, IDeserializer &data);
};

}
