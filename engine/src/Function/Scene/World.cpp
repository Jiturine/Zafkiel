#include "Function/Scene/World.h"
#include "Function/Scene/Components.h"
#include "Core/Meta/Serializer/CustomSerialize.h"
#include "Function/Render/Model.h"
#include "Resource/AssetManager.h"
#include "Resource/ModelAsset.h"

namespace Zafkiel
{

Entity World::GetParent(Entity entity) const
{
    return HasEntity(entity) ? GetEntityByID(hierarchy.GetParent(entity.GetHandle())) : Entity::null;
}

std::vector<Entity> World::GetChildren(Entity entity) const
{
    std::vector<Entity> children;
    if (HasEntity(entity))
        for (auto child : hierarchy.GetChildren(entity.GetHandle())) children.push_back(GetEntityByID(child));
    return children;
}

bool World::SetParent(Entity child, Entity parent, ReparentMode mode)
{
    if (!HasEntity(child) || (parent.GetHandle() != entt::null && !HasEntity(parent)))
    {
        Log::Error("Cannot reparent invalid entities or entities from another World");
        return false;
    }
    const auto id = child.GetHandle();
    const auto parentID = parent.GetHandle();
    if (!hierarchy.CanReparent(id, parentID))
    {
        Log::Error("Cannot create a cycle in scene hierarchy");
        return false;
    }
    if (hierarchy.GetParent(id) == parentID) return true;
    mat4 local;
    const bool preserve = mode == ReparentMode::KeepWorld && child.HasComponent<TransformComponent>();
    if (preserve && !transformSystem.ResolveLocalMatrix(parentID, GetWorldMatrix(child), local)) return false;
    hierarchy.Reparent(id, parentID);
    if (preserve) child.GetComponent<TransformComponent>().SetLocalMatrix(local);
    return true;
}

mat4 World::GetWorldMatrix(Entity entity) const
{
    return HasEntity(entity) ? transformSystem.GetWorldMatrix(entity.GetHandle()) : mat4(1.0f);
}

bool World::SetWorldMatrix(Entity entity, const mat4 &matrix)
{
    return HasEntity(entity) && transformSystem.SetWorldMatrix(entity.GetHandle(), matrix);
}

void World::DestroyEntity(Entity entity)
{
    if (!HasEntity(entity)) return;
    for (Entity child : GetChildren(entity)) SetParent(child, Entity::null, ReparentMode::KeepWorld);
    scriptSystem.RemoveScripts(entity.GetUUID());
    hierarchy.RemoveEntity(entity.GetHandle());
    EntityIDToUUID.erase(entity.GetHandle());
    UUIDToEntityID.erase(entity.GetUUID());
    registry.destroy(entity.GetHandle());
}

void World::InstantiateModelNode(const ModelAssetNode &node, Entity nodeEntity)
{
    nodeEntity.GetComponent<TransformComponent>().SetLocalMatrix(node.localTransform);

    for (auto modelMesh : node.meshes)
    {
        Entity meshEntity = SpawnEntity(TransformComponent{}, TagComponent{node.name, "Object"}, MeshComponent{modelMesh.mesh}, MaterialComponent{modelMesh.material});
        meshEntity.SetParent(nodeEntity, ReparentMode::KeepLocal);
    }
    for (auto child : node.children)
    {
        Entity childEntity = SpawnEntity(TransformComponent{}, TagComponent{child.name, "Object"});
        childEntity.SetParent(nodeEntity, ReparentMode::KeepLocal);
        InstantiateModelNode(child, childEntity);
    }
}

Entity World::InstantiateModel(AssetHandle model)
{
    const auto asset = AssetManager::Instance().LoadAsset(model);
    if (!asset || asset->GetAssetType() != AssetType::Model)
    {
        Log::Error("Cannot instantiate model asset {}", static_cast<uint64>(model));
        return Entity::null;
    }
    const auto &rootNode = asset.As<ModelAsset>()->GetRootNode();
    Entity modelEntity = SpawnEntity(TransformComponent{}, TagComponent{rootNode.name.empty() ? "Model" : rootNode.name, "Object"});

    InstantiateModelNode(rootNode, modelEntity);

    return modelEntity;
}

}
