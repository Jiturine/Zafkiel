#include "Resource/FileAssetManager.h"
#include "Core/Meta/Serializer/YamlSerializer.h"
#include "Resource/AssetLoaders/FontLoader.h"
#include "Resource/AssetLoaders/MaterialLoader.h"
#include "Resource/AssetLoaders/MeshLoader.h"
#include "Resource/AssetLoaders/ModelLoader.h"
#include "Resource/AssetLoaders/SceneLoader.h"
#include "Resource/AssetLoaders/Texture2DLoader.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"

namespace Zafkiel
{

FileAssetManager::~FileAssetManager()
{
    if (AssetManager::instancePtr == this) AssetManager::instancePtr = nullptr;
}

bool FileAssetManager::IsAssetValid(AssetHandle handle) const
{
    return assetRegistry.contains(handle);
}

bool FileAssetManager::IsAssetLoaded(AssetHandle handle) const
{
    return loadedAssets.contains(handle);
}

Ref<AssetMetadata> FileAssetManager::GetAssetMetadata(AssetHandle handle)
{
    if (const auto found = assetRegistry.find(handle); found != assetRegistry.end())
        return found->second;
    Log::Error("Asset handle {} is not registered", static_cast<uint64>(handle));
    return nullptr;
}

Path FileAssetManager::GetAssetPath(AssetHandle handle) const
{
    if (const auto found = assetRegistry.find(handle); found != assetRegistry.end())
        return assetDirectory / found->second->filePath;
    return {};
}

Path FileAssetManager::NormalizeAssetPath(const Path &path) const
{
    if (assetDirectory.empty() || path.empty()) return {};
    std::error_code error;
    const auto absolute = std::filesystem::weakly_canonical(assetDirectory / path, error);
    if (error) return {};
    const auto relative = absolute.lexically_relative(assetDirectory);
    if (relative.empty() || *relative.begin() == "..") return {};
    return relative;
}

AssetHandle FileAssetManager::GetRegisteredAsset(const Path &assetPath) const
{
    const auto path = NormalizeAssetPath(assetPath);
    if (const auto found = registeredFiles.find(path.string()); found != registeredFiles.end())
        return found->second;
    return AssetHandle{0};
}

bool FileAssetManager::IsFileRegistered(const Path &assetPath) const
{
    return static_cast<uint64>(GetRegisteredAsset(assetPath)) != 0;
}

bool FileAssetManager::RegisterAssets(const Path &directory)
{
    // 无论切换成功与否，都不能让新项目继续查询到旧项目的句柄。
    loadedAssets.clear();
    assetRegistry.clear();
    registeredFiles.clear();
    loadingDependencies.clear();
    assetDirectory.clear();

    std::error_code error;
    const auto root = std::filesystem::weakly_canonical(directory, error);
    if (directory.empty() || error || !std::filesystem::is_directory(root, error) || error)
    {
        Log::Error("Invalid asset directory: {}", directory.string());
        return false;
    }
    assetDirectory = root;

    std::vector<Path> metadataPaths;
    std::filesystem::recursive_directory_iterator entry(root, error), end;
    while (!error && entry != end)
    {
        if (entry->is_regular_file(error) && entry->path().extension() == ".meta")
            metadataPaths.push_back(entry->path());
        if (!error) entry.increment(error);
    }
    if (error)
    {
        Log::Error("Cannot scan asset directory '{}': {}", directory.string(), error.message());
        return false;
    }
    // 重复 UUID 的报错顺序不受文件系统遍历顺序影响。
    std::ranges::sort(metadataPaths);
    bool success = true;
    for (const auto &path : metadataPaths)
        if (!RegisterAsset(path)) success = false;
    return success;
}

bool FileAssetManager::RegisterAsset(const Path &metadataPath)
{
    const auto relativeMetadataPath = NormalizeAssetPath(metadataPath);
    if (relativeMetadataPath.empty() || relativeMetadataPath.extension() != ".meta")
    {
        Log::Error("Metadata must be a .meta file inside the asset directory: {}", metadataPath.string());
        return false;
    }
    Path assetPath = relativeMetadataPath;
    assetPath.replace_extension("");
    // 同时检查资源文件的真实位置，避免符号链接绕过根目录限制。
    if (NormalizeAssetPath(assetPath).empty()) return false;
    std::error_code error;
    if (!std::filesystem::is_regular_file(assetDirectory / assetPath, error) || error)
    {
        Log::Error("Metadata has no corresponding asset file: {}", assetPath.string());
        return false;
    }

    Ref<FileAssetMetadata> metadata;
    // YAML 库通过异常报告损坏输入；只在文件读取边界捕获并转换成失败结果。
    try
    {
        const YamlDeserializer data(FileSystem::ReadText(assetDirectory / relativeMetadataPath));
        if (!data.IsMap() || !data["Type"].IsScalar() || !data["AssetHandle"].IsScalar() ||
            !data["Dependencies"].IsSeq())
        {
            Log::Error("Invalid asset metadata: {}", metadataPath.string());
            return false;
        }
        const auto name = data["Type"].As<std::string>();
        const auto &types = GetType<AssetType>()->As<Enum>()->GetItems();
        const auto type = std::ranges::find_if(types, [&](const auto &item) { return item.name == name; });
        if (type == types.end())
        {
            Log::Error("Unknown asset type '{}' in {}", name, metadataPath.string());
            return false;
        }
        auto serializer = CreateAssetMetadataSerializer(static_cast<AssetType>(type->value));
        if (!serializer)
        {
            Log::Error("Unsupported file asset type '{}' in {}", name, metadataPath.string());
            return false;
        }
        if (static_cast<AssetType>(type->value) == AssetType::Texture2D)
        {
            const auto format = data["Format"].As<std::string>();
            const auto &formats = GetType<ImageFormat>()->As<Enum>()->GetItems();
            if (std::ranges::none_of(formats, [&](const auto &item) { return item.name == format; }))
            {
                Log::Error("Unknown texture format '{}' in {}", format, metadataPath.string());
                return false;
            }
        }
        metadata = serializer->Deserialize(data, assetPath);
    }
    catch (const YAML::Exception &error)
    {
        Log::Error("Cannot read metadata '{}': {}", metadataPath.string(), error.what());
        return false;
    }
    if (static_cast<uint64>(metadata->handle) == 0)
    {
        Log::Error("Asset handle cannot be zero: {}", metadataPath.string());
        return false;
    }
    if (const auto found = assetRegistry.find(metadata->handle);
        found != assetRegistry.end() && found->second->filePath != assetPath)
    {
        Log::Error("Duplicate asset handle {}: '{}' and '{}'", static_cast<uint64>(metadata->handle),
            found->second->filePath.string(), assetPath.string());
        return false;
    }
    if (const auto found = registeredFiles.find(assetPath.string()); found != registeredFiles.end())
    {
        loadedAssets.erase(found->second);
        assetRegistry.erase(found->second);
    }
    registeredFiles[assetPath.string()] = metadata->handle;
    assetRegistry[metadata->handle] = metadata;
    loadedAssets.erase(metadata->handle);
    return true;
}

Ref<Asset> FileAssetManager::GetAsset(AssetHandle handle)
{
    if (const auto found = loadedAssets.find(handle); found != loadedAssets.end()) return found->second;
    auto metadata = GetAssetMetadata(handle).As<FileAssetMetadata>();
    if (!metadata) return nullptr;
    std::error_code error;
    const auto path = GetAssetPath(handle);
    if (!std::filesystem::is_regular_file(path, error) || error)
    {
        Log::Error("Asset file is missing: {}", path.string());
        return nullptr;
    }

    Scope<AssetLoader> loader;
    switch (metadata->type)
    {
    case AssetType::Scene: loader = CreateScope<SceneLoader>(); break;
    case AssetType::Model: loader = CreateScope<ModelLoader>(); break;
    case AssetType::Mesh: loader = CreateScope<MeshLoader>(); break;
    case AssetType::Material: loader = CreateScope<MaterialLoader>(); break;
    case AssetType::Texture2D: loader = CreateScope<Texture2DLoader>(); break;
    case AssetType::Font: loader = CreateScope<FontLoader>(); break;
    default: return nullptr;
    }
    Ref<Asset> asset;
    try
    {
        asset = loader->Load(metadata, assetDirectory);
    }
    catch (const YAML::Exception &error)
    {
        Log::Error("Cannot load asset '{}': {}", path.string(), error.what());
        return nullptr;
    }
    if (asset) loadedAssets[handle] = asset;
    return asset;
}

Ref<Asset> FileAssetManager::LoadAsset(AssetHandle handle)
{
    const auto metadata = GetAssetMetadata(handle);
    if (!metadata) return nullptr;
    if (!loadingDependencies.insert(handle).second)
    {
        Log::Error("Cyclic asset dependency at handle {}", static_cast<uint64>(handle));
        return nullptr;
    }
    for (auto dependency : metadata->dependencies)
    {
        if (!LoadAsset(dependency))
        {
            loadingDependencies.erase(handle);
            return nullptr;
        }
    }
    loadingDependencies.erase(handle);
    return GetAsset(handle);
}

}
