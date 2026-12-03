#pragma once
#include "Resource/FileAssetMetadata.h"
#include "editor/Resource/AssimpImporter.h"
#include "Resource/ModelAsset.h"

namespace Zafkiel 
{

struct GltfMetalnessRoughness
{
    AssetHandle metalnessTexture{0};
    AssetHandle roughnessTexture{0};
};

struct GltfMetalnessRoughnessPaths
{
    Path metalnessTexturePath;
    Path roughnessTexturePath;
};

class ModelImporter
{
  public:
    Ref<FileAssetMetadata> Import(const Path &assetPath, ShaderFamily shaderFamily = ShaderFamily::BlinnPhong,
                                 std::optional<Path> outputDirectory = {});

  private:
    AssetHandle ImportMaterial(uint32 materialIndex, const AssimpMaterial &material, ShaderFamily shaderFamily);
    AssetHandle ImportAssimpTexture(const AssimpTexture &texture, ImageFormat format);
    GltfMetalnessRoughness ImportGltfMetalnessRoughtnessTexture(const AssimpTexture &texture);
    Path SaveEmbeddedTexture(const AssimpTexture &texture);
    GltfMetalnessRoughnessPaths SaveSeparateMetalnessRoughnessTexture(const AssimpTexture &texture);
    Path SaveMesh(uint32 meshIndex, const aiMesh *mesh);
    void ImportModelNode(const AssimpNode &node, ModelAssetNode &modelAssetNode);
    void SerializeModelNode(ModelAssetNode &node, ISerializer &serializer);
    
    std::unordered_map<uint32, AssetHandle> materialMap;
    std::unordered_map<uint32, uint32> materialNormalUVSets;
    std::unordered_set<std::string> usedMaterialFileNames;
    std::unordered_map<std::string, AssetHandle> registeredEmbeddedTextures;
    std::unordered_map<std::string, Path> copiedTextures;
    std::unordered_map<std::string, GltfMetalnessRoughness> registeredGltfMetalnessRoughnessTextures;
    std::unordered_map<uint32, AssetHandle> registeredMeshes;
    AssetHandle modelHandle;
    Path modelAssetPath;
    Path modelDirectory;
    Path modelGeneratedDirectory;
    uint32 unnamedMaterialIndex = 0;
    bool copySourceTextures = false;
    bool importFailed = false;
};


}
