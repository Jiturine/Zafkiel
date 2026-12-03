#include "editor/Resource/EditorAssetManager.h"
#include "editor/Resource/AssimpImporter.h"
#include <assimp/Importer.hpp>
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"
#include "editor/Resource/AssetImporters/MeshImporter.h"
#include "editor/Resource/AssetImporters/ModelImporter.h"
#include "editor/Resource/AssetImporters/Texture2DImporter.h"
#include "editor/Resource/AssetImporters/SceneImporter.h"
#include "editor/Resource/AssetImporters/MaterialImporter.h"
#include "editor/Resource/AssetImporters/FontImporter.h"

namespace Zafkiel
{

AssetHandle EditorAssetManager::GetOrCreateAssetHandle(const Path &assetPath) const
{
    const auto handle = GetRegisteredAsset(assetPath);
    return static_cast<uint64>(handle) != 0 ? handle : AssetHandle{};
}

AssetHandle EditorAssetManager::ImportAsset(const Path &assetPath)
{
    if (assetPath.extension().string() == ".meta")
    {
        Log::Error("Cannot Import Meta File!");
        return {};
    }
    if (registeredFiles.contains(assetPath.string()))
    {
        return registeredFiles.at(assetPath.string());
    }
    std::string ext = assetPath.extension().string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".png" || ext == ".tga" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" ||
        ext == ".psd" || ext == ".gif" || ext == ".hdr" || ext == ".pic" || ext == ".pnm")
    {
        return ImportTexture2D(assetPath);
    }
    else if (ext == ".zaf")
    {
        return ImportScene(assetPath);
    }
    else if (ext == ".mesh")
    {
        return ImportMesh(assetPath);
    }
    else if (ext == ".ttf")
    {
        return ImportFont(assetPath);
    }
    // 优先识别引擎格式，Assimp 也会把 .mesh 当作 Ogre 文件。
    else if (Assimp::Importer{}.IsExtensionSupported(ext))
    {
        return ImportModel(assetPath);
    }
    else
    {
        Log::Error("Unknown asset type!");
        return {};
    }
}

AssetHandle EditorAssetManager::ImportMaterial(const Path &path)
{
    MaterialImporter importer;
    auto metadata = importer.Import(path);

    assetRegistry[metadata->handle] = metadata;
    registeredFiles[metadata->filePath.string()] = metadata->handle;

    Scope<AssetMetadataSerializer> serializer = CreateAssetMetadataSerializer(AssetType::Material);
    std::string metadataStr = serializer->Serialize(metadata);
    FileSystem::SaveText(GetAssetDirectory() / (metadata->filePath.string() + ".meta"), metadataStr);

    return metadata->handle;
}

AssetHandle EditorAssetManager::ImportModel(const Path &path, ShaderFamily shaderFamily)
{
    ModelImporter importer;
    auto metadata = importer.Import(path, shaderFamily);
    if (!metadata) return AssetHandle{0};

    assetRegistry[metadata->handle] = metadata;
    registeredFiles[metadata->filePath.string()] = metadata->handle;

    Scope<AssetMetadataSerializer> serializer = CreateAssetMetadataSerializer(AssetType::Model);
    std::string metadataStr = serializer->Serialize(metadata);
    FileSystem::SaveText(GetAssetDirectory() / (metadata->filePath.string() + ".meta"), metadataStr);

    return metadata->handle;
}

AssetHandle EditorAssetManager::ImportModelFile(const Path &source, const Path &destination, ShaderFamily shaderFamily)
{
    std::error_code error;
    const Path folder = std::filesystem::weakly_canonical(GetAssetDirectory() / destination, error);
    const auto relative = folder.lexically_relative(GetAssetDirectory());
    if (error || relative.empty() || *relative.begin() == ".." ||
        !std::filesystem::is_directory(folder, error) || error) return AssetHandle{0};
    const Path file = std::filesystem::canonical(source, error);
    std::string extension = file.extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (error || !std::filesystem::is_regular_file(file, error) || error ||
        !Assimp::Importer{}.IsExtensionSupported(extension)) return AssetHandle{0};
    const Path generated = folder / (file.stem().string() + "_generated");
    if (std::filesystem::exists(generated, error) || error)
    {
        Log::Error("Model import destination already exists: {}", generated.string());
        return AssetHandle{0};
    }
    // 新导入只写入这个独立目录；失败时恢复索引，不影响已有场景或资产。
    const auto oldRegistry = assetRegistry;
    const auto oldFiles = registeredFiles;
    const auto oldLoaded = loadedAssets;
    AssetHandle handle{0};
    try
    {
        ModelImporter importer;
        if (auto metadata = importer.Import(file, shaderFamily, Path(relative)))
        {
            assetRegistry[metadata->handle] = metadata;
            registeredFiles[metadata->filePath.string()] = metadata->handle;
            if (FileSystem::SaveTextAtomic(GetAssetDirectory() / (metadata->filePath.string() + ".meta"),
                CreateAssetMetadataSerializer(AssetType::Model)->Serialize(metadata)))
            {
                FileAssetManager validation;
                if (validation.RegisterAssets(GetAssetDirectory()) && validation.LoadAsset(metadata->handle)) handle = metadata->handle;
            }
        }
    }
    catch (const std::filesystem::filesystem_error &failure) { Log::Error("Model import failed: {}", failure.what()); }
    if (static_cast<uint64>(handle) == 0)
    {
        assetRegistry = oldRegistry;
        registeredFiles = oldFiles;
        loadedAssets = oldLoaded;
        // generated 已验证为本次新建的具体子目录，绝不清理来源文件或目标父目录。
        std::filesystem::remove_all(generated, error);
        if (error) Log::Error("Cannot remove incomplete model import '{}': {}", generated.string(), error.message());
    }
    return handle;
}

AssetHandle EditorAssetManager::ImportMesh(const Path &path)
{
    MeshImporter importer;
    auto metadata = importer.Import(path);

    assetRegistry[metadata->handle] = metadata;
    registeredFiles[metadata->filePath.string()] = metadata->handle;

    Scope<AssetMetadataSerializer> serializer = CreateAssetMetadataSerializer(AssetType::Mesh);
    std::string metadataStr = serializer->Serialize(metadata);
    FileSystem::SaveText(GetAssetDirectory() / (metadata->filePath.string() + ".meta"), metadataStr);

    return metadata->handle;
}

AssetHandle EditorAssetManager::ImportFont(const Path &path)
{
    FontImporter importer;
    auto metadata = importer.Import(path);

    assetRegistry[metadata->handle] = metadata;
    registeredFiles[metadata->filePath.string()] = metadata->handle;

    Scope<AssetMetadataSerializer> serializer = CreateAssetMetadataSerializer(AssetType::Font);
    std::string metadataStr = serializer->Serialize(metadata);
    FileSystem::SaveText(GetAssetDirectory() / (metadata->filePath.string() + ".meta"), metadataStr);

    return metadata->handle;
}

AssetHandle EditorAssetManager::ImportScene(const Path &path)
{
    SceneImporter importer;
    auto metadata = importer.Import(path);

    assetRegistry[metadata->handle] = metadata;
    registeredFiles[metadata->filePath.string()] = metadata->handle;

    Scope<AssetMetadataSerializer> serializer = CreateAssetMetadataSerializer(AssetType::Scene);
    std::string metadataStr = serializer->Serialize(metadata);
    FileSystem::SaveText(GetAssetDirectory() / (metadata->filePath.string() + ".meta"), metadataStr);

    return metadata->handle;
}

AssetHandle EditorAssetManager::ImportTexture2D(const Path &path, ImageFormat format)
{
    if (const auto found = registeredFiles.find(path.string()); found != registeredFiles.end())
    {
        const auto metadata = assetRegistry.at(found->second);
        if (metadata->type != AssetType::Texture2D)
        {
            Log::Error("Registered asset is not a texture: {}", path.string());
            return AssetHandle{0};
        }
        if (metadata->detail.As<Texture2DMetadata>().format != format)
            Log::Warn("Texture '{}' is reused with a different requested color format", path.string());
        return found->second;
    }
    Texture2DImporter importer;
    auto metadata = importer.Import(path, format);

    assetRegistry[metadata->handle] = metadata;
    registeredFiles[metadata->filePath.string()] = metadata->handle;

    Scope<AssetMetadataSerializer> serializer = CreateAssetMetadataSerializer(AssetType::Texture2D);
    std::string metadataStr = serializer->Serialize(metadata);
    FileSystem::SaveText(GetAssetDirectory() / (metadata->filePath.string() + ".meta"), metadataStr);

    return metadata->handle;
}

}
