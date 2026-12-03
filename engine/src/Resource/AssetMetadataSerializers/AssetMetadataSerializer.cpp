#include "Resource/AssetMetadataSerializers/FontMetadataSerializer.h"
#include "Resource/AssetMetadataSerializers/MaterialMetadataSerializer.h"
#include "Resource/AssetMetadataSerializers/MeshMetadataSerializer.h"
#include "Resource/AssetMetadataSerializers/ModelMetadataSerializer.h"
#include "Resource/AssetMetadataSerializers/SceneMetadataSerializer.h"
#include "Resource/AssetMetadataSerializers/Texture2DMetadataSerializer.h"

namespace Zafkiel
{

Scope<AssetMetadataSerializer> CreateAssetMetadataSerializer(AssetType type)
{
    switch (type)
    {
    case AssetType::Scene: return CreateScope<SceneMetadataSerializer>();
    case AssetType::Model: return CreateScope<ModelMetadataSerializer>();
    case AssetType::Mesh: return CreateScope<MeshMetadataSerializer>();
    case AssetType::Material: return CreateScope<MaterialMetadataSerializer>();
    case AssetType::Texture2D: return CreateScope<Texture2DMetadataSerializer>();
    case AssetType::Font: return CreateScope<FontMetadataSerializer>();
    default: return nullptr;
    }
}

}
