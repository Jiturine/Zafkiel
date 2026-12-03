#include "Core/Meta/Serializer/BinarySerializer.h"
#include "editor/Resource/AssetImporters/ModelImporter.h"
#include "editor/Resource/EditorAssetManager.h"
#include "Resource/AssetMetadataSerializers/MaterialMetadataSerializer.h"
#include <stb_image.h>
#include <stb_image_write.h>
#include <assimp/GltfMaterial.h>

namespace Zafkiel 
{

namespace
{
std::string SanitizeFileName(std::string value)
{
    for (char &character : value)
    {
        if (character == '/' || character == '\\' || character == ':' || character == '*' ||
            character == '?' || character == '"' || character == '<' || character == '>' || character == '|')
            character = '_';
    }
    return value;
}

vec2 GetTextureCoordinates(const MeshVertex &vertex, uint32 uvSet)
{
    switch (uvSet)
    {
    case 1: return vertex.texCoords1;
    case 2: return vertex.texCoords2;
    case 3: return vertex.texCoords3;
    default: return vertex.texCoords;
    }
}

void GenerateTangents(std::vector<MeshVertex> &vertices, const std::vector<uint32> &indices, uint32 uvSet)
{
    std::vector<vec3> tangents(vertices.size(), vec3(0.0f));
    std::vector<vec3> bitangents(vertices.size(), vec3(0.0f));
    for (size_t index = 0; index + 2 < indices.size(); index += 3)
    {
        const uint32 i0 = indices[index];
        const uint32 i1 = indices[index + 1];
        const uint32 i2 = indices[index + 2];
        if (i0 >= vertices.size() || i1 >= vertices.size() || i2 >= vertices.size())
            continue;

        const vec3 edge1 = vertices[i1].position - vertices[i0].position;
        const vec3 edge2 = vertices[i2].position - vertices[i0].position;
        const vec2 delta1 = GetTextureCoordinates(vertices[i1], uvSet) - GetTextureCoordinates(vertices[i0], uvSet);
        const vec2 delta2 = GetTextureCoordinates(vertices[i2], uvSet) - GetTextureCoordinates(vertices[i0], uvSet);
        const float determinant = delta1.x * delta2.y - delta1.y * delta2.x;
        if (std::abs(determinant) < 1.0e-8f)
            continue;
        const float inverse = 1.0f / determinant;
        const vec3 tangent = (edge1 * delta2.y - edge2 * delta1.y) * inverse;
        const vec3 bitangent = (edge2 * delta1.x - edge1 * delta2.x) * inverse;
        for (const uint32 vertexIndex : {i0, i1, i2})
        {
            tangents[vertexIndex] += tangent;
            bitangents[vertexIndex] += bitangent;
        }
    }

    for (size_t index = 0; index < vertices.size(); ++index)
    {
        const vec3 normal = glm::normalize(vertices[index].normal);
        vec3 tangent = tangents[index] - normal * vec3::dot(normal, tangents[index]);
        if (vec3::dot(tangent, tangent) < 1.0e-8f)
        {
            const vec3 axis = std::abs(normal.z) < 0.999f ? vec3(0.0f, 0.0f, 1.0f) : vec3(0.0f, 1.0f, 0.0f);
            tangent = vec3::cross(axis, normal);
        }
        tangent = glm::normalize(tangent);
        const float handedness = vec3::dot(vec3::cross(normal, tangent), bitangents[index]) < 0.0f ? -1.0f : 1.0f;
        vertices[index].tangent = vec4(tangent, handedness);
    }
}
}

AssetHandle ModelImporter::ImportMaterial(uint32 materialIndex, const AssimpMaterial &material, ShaderFamily shaderFamily)
{
    std::string materialName = material.GetName();
    if (materialName.empty()) 
        materialName = std::format("Unnamed_Material_{}", unnamedMaterialIndex++);
    materialName = SanitizeFileName(materialName);

    std::string materialFileName = materialName;
    if (!usedMaterialFileNames.insert(materialFileName).second)
    {
        materialFileName = std::format("{}_{}", materialName, materialIndex);
        usedMaterialFileNames.insert(materialFileName);
    }

    Path materialFilePath = modelGeneratedDirectory / "materials" / (materialFileName + ".mat");
    AssetHandle materialHandle = EditorAssetManager::Instance().GetOrCreateAssetHandle(materialFilePath);
    
    MaterialAsset materialAsset(materialHandle, materialName, shaderFamily);

    if (shaderFamily == ShaderFamily::BlinnPhong)
    {
        // Blinn-Phong 模型 颜色值
        // vec3 color;
        // if (material.GetVec3(AI_MATKEY_COLOR_DIFFUSE, color))
        //     materialData.SetUniform("AlbedoColor", color);
        // else
        //     materialData.SetUniform("AlbedoColor", vec3(1.0f));

        // if (material.GetVec3(AI_MATKEY_COLOR_SPECULAR, color))
        //     materialData.SetUniform("SpecularColor", color);
        // else
        //     materialData.SetUniform("SpecularColor", vec3(0.0f));

        // 读取纹理
        if (AssimpTexture diffuseTexture; material.GetTexture(aiTextureType_DIFFUSE, diffuseTexture))
        {
            // albedo 纹理是sRGB的，其他不是
            AssetHandle textureHandle = ImportAssimpTexture(diffuseTexture, ImageFormat::RGBA8_sRGB);
            materialAsset.SetTexture2D("DiffuseTexture", textureHandle);
            materialAsset.SetUInt("DiffuseTexCoord", std::min(diffuseTexture.GetUVIndex(), 3u));
        }
        // if (AssimpTexture specularTexture; material.GetTexture(aiTextureType_SPECULAR, specularTexture))
        // {
        //     AssetHandle textureHandle = ImportAssimpTexture(specularTexture, materialHandle);
        //     materialData.SetTexture2D("SpecularTexture", textureHandle);
        // }
    }
    else if (shaderFamily == ShaderFamily::PBR)
    {
        vec4 baseColor(1.0f);
        if (!material.GetVec4(AI_MATKEY_BASE_COLOR, baseColor))
            material.GetVec4(AI_MATKEY_COLOR_DIFFUSE, baseColor);
        // Assimp supplies glTF's default metallic factor (1); formats without
        // PBR properties should remain dielectric rather than become metals.
        float metalness = 0.0f, roughness = 1.0f;
        material.GetFloat(AI_MATKEY_METALLIC_FACTOR, metalness);
        material.GetFloat(AI_MATKEY_ROUGHNESS_FACTOR, roughness);
        auto &params = materialAsset.GetParameters();
        params["BaseColorFactor"] = MaterialAssetParameter(MaterialAssetParameterType::Vec4, baseColor);
        std::string alphaMode;
        material.GetString(AI_MATKEY_GLTF_ALPHAMODE, alphaMode);
        float alphaCutoff = 0.5f;
        material.GetFloat(AI_MATKEY_GLTF_ALPHACUTOFF, alphaCutoff);
        // Packed factors: metallic, roughness, alpha cutoff, alpha-mask enabled.
        params["SurfaceFactors"] = MaterialAssetParameter(MaterialAssetParameterType::Vec4,
            vec4(metalness, roughness, alphaCutoff, alphaMode == "MASK" ? 1.0f : 0.0f));
        AssimpTexture diffuseTexture;
        if (material.GetTexture(aiTextureType_BASE_COLOR, diffuseTexture) ||
            material.GetTexture(aiTextureType_DIFFUSE, diffuseTexture))
        {
            // albedo 纹理是sRGB的，其他不是
            AssetHandle textureHandle = ImportAssimpTexture(diffuseTexture, ImageFormat::RGBA8_sRGB);
            materialAsset.SetTexture2D("DiffuseTexture", textureHandle);
            materialAsset.SetUInt("DiffuseTexCoord", std::min(diffuseTexture.GetUVIndex(), 3u));
        }
        if (AssimpTexture normalTexture; material.GetTexture(aiTextureType_NORMALS, normalTexture))
        {
            AssetHandle textureHandle = ImportAssimpTexture(normalTexture, ImageFormat::RGBA8);
            materialAsset.SetTexture2D("NormalTexture", textureHandle);
            const uint32 uvSet = std::min(normalTexture.GetUVIndex(), 3u);
            materialAsset.SetUInt("NormalTexCoord", uvSet);
            materialNormalUVSets[materialIndex] = uvSet;
        }
        // gltf
        if (AssimpTexture texture; material.GetTexture(aiTextureType_GLTF_METALLIC_ROUGHNESS, texture))
        {
            auto metalnessRoughness = ImportGltfMetalnessRoughtnessTexture(texture);
            materialAsset.SetTexture2D("MetalnessTexture", metalnessRoughness.metalnessTexture);
            materialAsset.SetTexture2D("RoughnessTexture", metalnessRoughness.roughnessTexture);
            const uint32 uvSet = std::min(texture.GetUVIndex(), 3u);
            materialAsset.SetUInt("MetalnessTexCoord", uvSet);
            materialAsset.SetUInt("RoughnessTexCoord", uvSet);
        }
        else 
        {
            if (AssimpTexture metalnessTexture; material.GetTexture(aiTextureType_METALNESS, metalnessTexture))
            {
                AssetHandle textureHandle = ImportAssimpTexture(metalnessTexture, ImageFormat::R8);
                materialAsset.SetTexture2D("MetalnessTexture", textureHandle);
                materialAsset.SetUInt("MetalnessTexCoord", std::min(metalnessTexture.GetUVIndex(), 3u));
            }
            if (AssimpTexture roughnessTexture; material.GetTexture(aiTextureType_DIFFUSE_ROUGHNESS, roughnessTexture))
            {
                AssetHandle textureHandle = ImportAssimpTexture(roughnessTexture, ImageFormat::R8);
                materialAsset.SetTexture2D("RoughnessTexture", textureHandle);
                materialAsset.SetUInt("RoughnessTexCoord", std::min(roughnessTexture.GetUVIndex(), 3u));
            }
        }
    }

    std::vector<AssetHandle> dependencies;
    for (auto &[paramName, param] : materialAsset.GetParameters())
    {
        if (param.type == MaterialAssetParameterType::SampledImage)
        {
            dependencies.push_back(param.assetHandle);
        }
    }

    auto materialMetadata = CreateRef<FileAssetMetadata>(materialHandle, AssetType::Material, dependencies, materialFilePath);
    materialMetadata->detail.As<MaterialMetadata>().name = materialName;
    
    // 生成meta文件
    MaterialMetadataSerializer metadataSerializer;
    std::string metadataStr = metadataSerializer.Serialize(materialMetadata);
    FileSystem::SaveText(EditorAssetManager::Instance().GetAssetDirectory() / (materialFilePath.string() + ".meta"), metadataStr); 

    // 生成.mat文件
    std::string materialStr = materialAsset.Serialize();
    FileSystem::SaveText(EditorAssetManager::Instance().GetAssetDirectory() / materialFilePath, materialStr); 
    
    // 注册meta文件 TODO: 考虑是否需要material register
    EditorAssetManager::Instance().RegisterAsset(materialFilePath.string() + ".meta");
    
    return materialHandle;
}

AssetHandle ModelImporter::ImportAssimpTexture(const AssimpTexture &texture, ImageFormat format)
{
    auto failure = [this] { importFailed = true; return AssetHandle{0}; };
    AssetHandle textureHandle;
    if (texture.IsEmbedded()) // 内嵌纹理
    {
        if (registeredEmbeddedTextures.contains(texture.GetPath().string()))
        {
            textureHandle = registeredEmbeddedTextures.at(texture.GetPath().string());
        }
        else
        {
            Path textureFilePath = SaveEmbeddedTexture(texture);
            if (textureFilePath.empty()) return failure();
            textureHandle = EditorAssetManager::Instance().ImportTexture2D(textureFilePath, format);
            registeredEmbeddedTextures[texture.GetPath().string()] = textureHandle;
        }
    }
    else // 外部文件路径
    {
        Path textureFilePath = modelDirectory / texture.GetPath();

        const Path absoluteTexturePath = std::filesystem::weakly_canonical(
            EditorAssetManager::Instance().GetAssetDirectory() / textureFilePath);
        const Path assetRoot = std::filesystem::weakly_canonical(EditorAssetManager::Instance().GetAssetDirectory());
        Path relativeTexturePath = absoluteTexturePath.lexically_relative(assetRoot);
        if (!copySourceTextures && (relativeTexturePath.empty() || *relativeTexturePath.begin() == ".."))
        {
            Log::Error("Model texture resolves outside the asset directory: {}", textureFilePath.string());
            return failure();
        }
        if (!std::filesystem::is_regular_file(absoluteTexturePath))
        {
            Log::Error("Model texture does not exist: {}", absoluteTexturePath.string());
            return failure();
        }
        if (copySourceTextures)
        {
            auto [it, inserted] = copiedTextures.try_emplace(absoluteTexturePath.string());
            if (inserted)
            {
                it->second = modelGeneratedDirectory / "source_textures" /
                    std::format("{}_{}", copiedTextures.size(), absoluteTexturePath.filename().string());
                std::error_code error;
                std::filesystem::create_directories((assetRoot / it->second).parent_path(), error);
                if (!error) std::filesystem::copy_file(absoluteTexturePath, assetRoot / it->second, error);
                if (error) { Log::Error("Cannot copy model texture: {}", error.message()); return failure(); }
            }
            relativeTexturePath = it->second;
        }
        textureFilePath = relativeTexturePath;

        if (EditorAssetManager::Instance().IsFileRegistered(textureFilePath))
        {
            textureHandle = EditorAssetManager::Instance().GetRegisteredAsset(textureFilePath);
        }
        else
        {
            textureHandle = EditorAssetManager::Instance().ImportTexture2D(textureFilePath, format);
        }
    }
    return textureHandle;
}

GltfMetalnessRoughness ModelImporter::ImportGltfMetalnessRoughtnessTexture(const AssimpTexture &texture)
{
    GltfMetalnessRoughness metalnessRoughness;
    std::string textureKey = texture.GetPath().string();

    if (registeredGltfMetalnessRoughnessTextures.contains(textureKey))
    {
        metalnessRoughness = registeredGltfMetalnessRoughnessTextures.at(textureKey);
    }
    else
    {
        auto texturePaths= SaveSeparateMetalnessRoughnessTexture(texture);
        if (texturePaths.metalnessTexturePath.empty() || texturePaths.roughnessTexturePath.empty())
        {
            importFailed = true;
            return {};
        }

        AssetHandle metalnessHandle = EditorAssetManager::Instance().ImportTexture2D(texturePaths.metalnessTexturePath, ImageFormat::R8);
        AssetHandle roughnessHandle = EditorAssetManager::Instance().ImportTexture2D(texturePaths.roughnessTexturePath, ImageFormat::R8);

        metalnessRoughness = {metalnessHandle, roughnessHandle};

        registeredGltfMetalnessRoughnessTextures[textureKey] = metalnessRoughness;
    }
    return metalnessRoughness;
}

Path ModelImporter::SaveEmbeddedTexture(const AssimpTexture &texture)
{
    const std::string textureName = SanitizeFileName(texture.GetPath().string());
    Path texturePath = EditorAssetManager::Instance().GetAssetDirectory() / modelGeneratedDirectory /
                       "embedded_textures" / std::format("embedded_texture_{}.png", textureName);
    std::filesystem::create_directories(texturePath.parent_path());
    if (texture.IsCompressed()) // 压缩纹理，例如 PNG/JPG
    {
        int width = 0, height = 0, channels = 0;
        auto rawData = stbi_load_from_memory(texture.GetData(), texture.GetDataSize(), &width, &height, &channels, 0);
        if (!rawData)
        {
            Log::Error("Failed to decode embedded image: {}", texture.GetPath().string());
            return {};
        }
        if (!stbi_write_png(texturePath.string().c_str(), width, height, channels, rawData, 0))
        {
            stbi_image_free(rawData);
            Log::Error("Failed to save embedded image: {}", texturePath.string());
            return {};
        }
        stbi_image_free(rawData);
    }
    else
    {
        // aiTexel is BGRA in memory. Convert explicitly instead of relying on
        // platform byte layout and accidentally swapping red/blue.
        const auto *source = reinterpret_cast<const aiTexel *>(texture.GetData());
        std::vector<uint8> rgba(texture.GetWidth() * texture.GetHeight() * 4);
        for (size_t index = 0; index < texture.GetWidth() * texture.GetHeight(); ++index)
        {
            rgba[index * 4 + 0] = source[index].r;
            rgba[index * 4 + 1] = source[index].g;
            rgba[index * 4 + 2] = source[index].b;
            rgba[index * 4 + 3] = source[index].a;
        }
        if (!stbi_write_png(texturePath.string().c_str(), texture.GetWidth(), texture.GetHeight(), 4,
                            rgba.data(), texture.GetWidth() * 4))
        {
            Log::Error("Failed to save embedded image: {}", texturePath.string());
            return {};
        }
    }
    return texturePath.RelativeTo(EditorAssetManager::Instance().GetAssetDirectory());
}

GltfMetalnessRoughnessPaths ModelImporter::SaveSeparateMetalnessRoughnessTexture(const AssimpTexture &texture)
{
    Path saveDir = EditorAssetManager::Instance().GetAssetDirectory() / modelGeneratedDirectory / "generated_textures";
    std::filesystem::create_directories(saveDir);

    Path metalnessTexturePath = saveDir / std::format("metalness_texture_{}.png", texture.GetPath().filename().stem().string());
    Path roughnessTexturePath = saveDir / std::format("roughness_texture_{}.png", texture.GetPath().filename().stem().string());

    int width = 0, height = 0, channels = 0;
    unsigned char* rawData = nullptr;

    if (texture.IsEmbedded())
    {
        // 内嵌纹理：从内存加载
        rawData = stbi_load_from_memory(texture.GetData(), texture.GetDataSize(), &width, &height, &channels, 4);
    }
    else
    {
        // 外部文件：从文件路径加载
        Path textureFilePath = EditorAssetManager::Instance().GetAssetDirectory() / modelDirectory / texture.GetPath();
        rawData = stbi_load(textureFilePath.string().c_str(), &width, &height, &channels, 4);
    }

    if (!rawData)
    {
        Log::Error("Failed to load metallic-roughness texture: {}", texture.GetPath().string());
        return {};
    }

    std::vector<uint8> metalnessData(width * height);
    std::vector<uint8> roughnessData(width * height);

    // B通道是metalness，G通道是roughness
    for (int i = 0; i < width * height; i++)
    {
        metalnessData[i] = rawData[i * 4 + 2];  // B通道
        roughnessData[i] = rawData[i * 4 + 1];  // G通道
    }

    // 保存为单通道PNG
    const bool metalnessSaved = stbi_write_png(metalnessTexturePath.string().c_str(), width, height, 1,
                                               metalnessData.data(), width);
    const bool roughnessSaved = stbi_write_png(roughnessTexturePath.string().c_str(), width, height, 1,
                                               roughnessData.data(), width);

    stbi_image_free(rawData);

    if (!metalnessSaved || !roughnessSaved)
    {
        Log::Error("Failed to save split metallic-roughness textures");
        return {};
    }

    return {metalnessTexturePath.RelativeTo(EditorAssetManager::Instance().GetAssetDirectory()),
            roughnessTexturePath.RelativeTo(EditorAssetManager::Instance().GetAssetDirectory())};
}

Path ModelImporter::SaveMesh(uint32 meshIndex, const aiMesh *mesh)
{
    Path meshPath = modelGeneratedDirectory / "meshes" / std::format("mesh_{}.mesh", meshIndex);
    std::vector<MeshVertex> vertices;
    std::vector<uint32> indices;

    for (size_t i = 0; i < mesh->mNumVertices; i++)
    {
        MeshVertex vertex{};
        vertex.position.x = mesh->mVertices[i].x;
        vertex.position.y = mesh->mVertices[i].y;
        vertex.position.z = mesh->mVertices[i].z; 
        if (mesh->HasNormals())
        {
            vertex.normal.x = mesh->mNormals[i].x;
            vertex.normal.y = mesh->mNormals[i].y;
            vertex.normal.z = mesh->mNormals[i].z;
        }
        else
            vertex.normal = vec3(0.0f, 1.0f, 0.0f);

        vec2 *textureCoordinates[] = {&vertex.texCoords, &vertex.texCoords1, &vertex.texCoords2, &vertex.texCoords3};
        for (uint32 uvSet = 0; uvSet < std::size(textureCoordinates); ++uvSet)
        {
            if (mesh->HasTextureCoords(uvSet))
                *textureCoordinates[uvSet] = vec2(mesh->mTextureCoords[uvSet][i].x, mesh->mTextureCoords[uvSet][i].y);
        }
        vertices.push_back(vertex);
    }
    for (size_t i = 0; i < mesh->mNumFaces; i++)
    {
        aiFace face = mesh->mFaces[i];
        for (size_t j = 0; j < face.mNumIndices; j++)
            indices.push_back(face.mIndices[j]);
    }

    const uint32 tangentUVSet = materialNormalUVSets.contains(mesh->mMaterialIndex)
                                    ? materialNormalUVSets.at(mesh->mMaterialIndex) : 0;
    GenerateTangents(vertices, indices, tangentUVSet);
    BinarySerializer serializer;
    serializer.BeginMap();

    serializer.Key("Vertices");
    serializer.WritePack(vertices.data(), vertices.size() * sizeof(MeshVertex));

    serializer.Key("Indices");
    serializer.WritePack(indices.data(), indices.size() * sizeof(uint32));

    serializer.EndMap();

    auto output = serializer.GetOutput();
    FileSystem::SaveBytes(EditorAssetManager::Instance().GetAssetDirectory() / meshPath, output);

    return meshPath;
}

Ref<FileAssetMetadata> ModelImporter::Import(const Path &assetPath, ShaderFamily shaderFamily, std::optional<Path> outputDirectory)
{
    AssimpImporter importer(EditorAssetManager::Instance().GetAssetDirectory() / assetPath);
    if (!importer.IsValid()) return nullptr;
    modelAssetPath = assetPath;
    modelDirectory = modelAssetPath.parent_path();
    copySourceTextures = outputDirectory.has_value();
    modelGeneratedDirectory = outputDirectory.value_or(modelDirectory) /
        std::format("{}_generated", assetPath.filename().stem().string());

    std::vector<AssetHandle> dependencies;

    for (auto [materialIndex, material] : importer.GetMaterials())
    {
        auto materialHandle = ImportMaterial(materialIndex, material, shaderFamily);
        materialMap[materialIndex] = materialHandle;
        dependencies.push_back(materialHandle);
    }
    if (importFailed) return nullptr;

    ModelAssetNode rootNode;
    ImportModelNode(importer.GetRootNode(), rootNode);
    for (auto &[_, mesh] : registeredMeshes)
    {
        dependencies.push_back(mesh);
    }
    
    YamlSerializer serializer;
    serializer.BeginMap();

    serializer.Key("Root");
    SerializeModelNode(rootNode, serializer);
    serializer.EndMap();

    Path modelPath = modelGeneratedDirectory / "model" / std::format("{}.model", assetPath.filename().stem().string());
    modelHandle = EditorAssetManager::Instance().GetOrCreateAssetHandle(modelPath);

    std::string modelStr = serializer.c_str();
    FileSystem::SaveText(EditorAssetManager::Instance().GetAssetDirectory() / modelPath, modelStr);

    auto metadata = CreateRef<FileAssetMetadata>(modelHandle, AssetType::Model, dependencies, modelPath);

    return metadata;
}

void ModelImporter::ImportModelNode(const AssimpNode &node, ModelAssetNode &modelAssetNode)
{
    modelAssetNode.localTransform = node.GetLocalTransform();
    modelAssetNode.name = node.GetName();

    for (auto [meshIndex, mesh] : node.GetMeshes())
    {
        AssetHandle meshHandle;
        if (registeredMeshes.contains(meshIndex))
        {
            meshHandle = registeredMeshes[meshIndex];
        }
        else 
        {
            Path meshPath = SaveMesh(meshIndex, mesh);
            meshHandle = EditorAssetManager::Instance().ImportAsset(meshPath);
            // ImportAsset preserves the existing handle on reimport. Refreshing
            // the metadata also evicts a possibly loaded copy of the old mesh.
            EditorAssetManager::Instance().RegisterAsset(meshPath.string() + ".meta");
            registeredMeshes[meshIndex] = meshHandle;
        }
        auto materialHandle = materialMap.at(mesh->mMaterialIndex);
        modelAssetNode.meshes.emplace_back(meshHandle, materialHandle);
    }

    for (auto child : node.GetChildren())
    {
        modelAssetNode.children.push_back(ModelAssetNode());
        ImportModelNode(child, modelAssetNode.children.back());
    }
}

void ModelImporter::SerializeModelNode(ModelAssetNode &node, ISerializer &serializer)
{
    serializer.BeginMap();
    serializer.Key("Name").Value(node.name);
    serializer.Key("LocalTransform").Value(node.localTransform);
    serializer.Key("Meshes").BeginSeq();
    for (auto &mesh : node.meshes)
    {
        serializer.BeginMap();
        serializer.Key("MeshHandle").Value(mesh.mesh);
        serializer.Key("MaterialHandle").Value(mesh.material);
        serializer.EndMap();
    }
    serializer.EndSeq();
    serializer.Key("Children").BeginSeq();
    for (auto &child : node.children)
    {
        SerializeModelNode(child, serializer);
    }
    serializer.EndSeq();
    
    serializer.EndMap();
}

}
