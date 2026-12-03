#include "Core/Project/Project.h"
#include "Core/Meta/Serializer/YamlSerializer.h"

namespace Zafkiel
{

Project::Project(const ProjectConfig &config, const Path &path) : config(config)
{
    std::error_code error;
    configPath = std::filesystem::absolute(path, error).lexically_normal();
    if (error) configPath.clear();
}

Path Project::ResolvePath(const Path &path) const
{
    return path.empty() ? Path{} : Path((GetRootDirectory() / path).lexically_normal());
}

Ref<Project> Project::Load(const Path &path)
{
    const auto text = FileSystem::ReadText(path);
    if (text.empty()) return nullptr;
    try
    {
        const YamlDeserializer data(text);
        if (!data.IsMap())
        {
            Log::Error("Project configuration must be a YAML map: {}", path.string());
            return nullptr;
        }
        const auto config = data.As<ProjectConfig>();
        if (config.name.empty() || config.assetDirectory.empty() || !config.windowWidth || !config.windowHeight ||
            (config.graphicsAPI != "OpenGL" && config.graphicsAPI != "Vulkan"))
        {
            Log::Error("Project name, asset directory and window size must be valid: {}", path.string());
            return nullptr;
        }
        auto project = CreateRef<Project>(config, path);
        return project->configPath.empty() ? Ref<Project>{} : project;
    }
    catch (const YAML::Exception &error)
    {
        // 第三方解析器的异常只在文件边界转换成错误结果，不作为引擎控制流。
        Log::Error("Cannot load project '{}': {}", path.string(), error.what());
        return nullptr;
    }
}

bool Project::Save() const
{
    return FileSystem::SaveTextAtomic(configPath, Zafkiel::Serialize(config));
}

void Serialization<ProjectConfig>::Serialize(const AnyRef instance, AnyRef, ISerializer &out)
{
    const auto &config = instance.As<ProjectConfig>();
    out.BeginMap();
    out.Key("name").Value(config.name);
    out.Key("startScene").Value(config.startScene);
    out.Key("assetDirectory").Value(config.assetDirectory);
    out.Key("libraryDirectory").Value(config.libraryDirectory);
    out.Key("scriptAssembly").Value(config.scriptAssembly);
    out.Key("windowWidth").Value(config.windowWidth);
    out.Key("windowHeight").Value(config.windowHeight);
    out.Key("graphicsAPI").Value(config.graphicsAPI);
    out.EndMap();
}

void Serialization<ProjectConfig>::Deserialize(AnyRef instance, AnyRef, IDeserializer &data)
{
    auto &config = instance.As<ProjectConfig>();
    if (data["name"]) config.name = data["name"].As<std::string>();
    if (data["startScene"]) config.startScene = data["startScene"].As<AssetHandle>();
    if (data["assetDirectory"]) config.assetDirectory = data["assetDirectory"].As<Path>();
    if (data["libraryDirectory"]) config.libraryDirectory = data["libraryDirectory"].As<Path>();
    if (data["scriptAssembly"]) config.scriptAssembly = data["scriptAssembly"].As<Path>();
    if (data["windowWidth"]) config.windowWidth = data["windowWidth"].As<uint32>();
    if (data["windowHeight"]) config.windowHeight = data["windowHeight"].As<uint32>();
    if (data["graphicsAPI"]) config.graphicsAPI = data["graphicsAPI"].As<std::string>();
}

}
