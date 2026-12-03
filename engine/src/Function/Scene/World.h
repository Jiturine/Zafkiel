#pragma once

#include "Function/Scene/Entity.h"
#include "Function/Scene/Hierarchy.h"
#include "Function/Scene/TransformSystem.h"
#include "Function/Scene/Components.h"
#include "Function/Script/ScriptSystem.h"
#include "Core/Meta/Reflection/Refl.h"
#include "Function/Render/Model.h"
#include "Resource/Asset.h"
#include "Resource/ModelAsset.h"

namespace Zafkiel
{

class WorldSerializer;

class World
{
  public:
    explicit World(const Ref<ScriptContext> &scriptContext = {})
        : transformSystem(registry, hierarchy), scriptSystem(scriptContext) {}
    World(const World &) = delete;
    World &operator=(const World &) = delete;
    World(World &&) = delete;
    World &operator=(World &&) = delete;

    template <typename... Components>
    Entity SpawnEntity(Components &&...components)
    {
        auto handle = registry.create();
        Entity entity(handle, registry, UUID(), this);
        hierarchy.AddEntity(handle);
        UUIDToEntityID[entity.GetUUID()] = handle;
        EntityIDToUUID[handle] = entity.GetUUID();
        if constexpr (sizeof...(Components) != 0)
            SpawnEntityRecursive(handle, std::forward<Components>(components)...);
        return entity;
    }
    Entity SpawnEntityWithUUID(UUID uuid)
    {
        if (uuid == UUID(0) || HasEntity(uuid))
        {
            Log::Error("Cannot spawn entity with zero or duplicate UUID: {}", static_cast<uint64_t>(uuid));
            return Entity::null;
        }
        auto handle = registry.create();
        Entity entity(handle, registry, uuid, this);
        hierarchy.AddEntity(handle);
        UUIDToEntityID[entity.GetUUID()] = handle;
        EntityIDToUUID[handle] = entity.GetUUID();
        return entity;
    }
    template <typename... Components, typename Func>
    void Each(Func &&func)
    {
        auto view = registry.view<Components...>();
        for (auto handle : view)
        {
            std::invoke(
                std::forward<Func>(func),
                Entity(handle, registry, EntityIDToUUID.at(handle), this),
                view.template get<Components>(handle)...);
        }
    }
    template <typename... Components>
    bool HasAny() const
    {
        auto view = registry.view<Components...>();
        return view.begin() != view.end();
    }
    bool HasEntity(EntityID id) const
    {
        return registry.valid(id);
    }
    bool HasEntity(UUID uuid) const
    {
        return UUIDToEntityID.contains(uuid);
    }
    bool HasEntity(Entity entity) const
    {
        return registry.valid(entity.GetHandle()) && &registry == entity.GetRegistry() &&
            EntityIDToUUID.at(entity.GetHandle()) == entity.GetUUID();
    }

    Entity GetEntityByID(EntityID id) const
    {
        if (!HasEntity(id)) return Entity::null;
        return Entity(id, registry, EntityIDToUUID.at(id), const_cast<World *>(this));
    }
    Entity GetEntityByUUID(UUID uuid) const
    {
        auto it = UUIDToEntityID.find(uuid);
        if (it != UUIDToEntityID.end())
        {
            return Entity(it->second, registry, uuid, const_cast<World *>(this));
        }
        Log::Error("Cannot Find Entity: {}", (uint64_t)uuid);
        return Entity();
    }
    std::vector<Entity> AllEntities() const
    {
        std::vector<Entity> entities;
        for (auto entity : registry.view<entt::entity>())
        {
            entities.emplace_back(entity, registry, EntityIDToUUID.at(entity), const_cast<World *>(this));
        }
        return entities;
    }
    std::vector<UUID> AllEntityUUIDs() const
    {
        std::vector<UUID> uuids;
        for (auto &[uuid, _] : UUIDToEntityID)
        {
            uuids.push_back(uuid);
        }
        return uuids;
    }
    // Preserve children as roots, retaining their world transforms where present.
    void DestroyEntity(Entity entity);
    Entity GetParent(Entity entity) const;
    std::vector<Entity> GetChildren(Entity entity) const;
    bool SetParent(Entity child, Entity parent, ReparentMode mode = ReparentMode::KeepWorld);
    mat4 GetWorldMatrix(Entity entity) const;
    bool SetWorldMatrix(Entity entity, const mat4 &matrix);
    const Hierarchy &GetHierarchy() const { return hierarchy; }
    ScriptSystem &GetScriptSystem() { return scriptSystem; }
    const ScriptSystem &GetScriptSystem() const { return scriptSystem; }
    Entity InstantiateModel(AssetHandle model);
    void InstantiateModelNode(const ModelAssetNode &node, Entity nodeEntity);

  private:
    template <typename T, typename... Remains>
    void SpawnEntityRecursive(EntityID handle, T &&component, Remains &&...remains)
    {
        registry.emplace<std::remove_cvref_t<T>>(handle, std::forward<T>(component));
        if constexpr (sizeof...(Remains) != 0)
            SpawnEntityRecursive(handle, std::forward<Remains>(remains)...);
    }
    mutable entt::registry registry;
    std::unordered_map<UUID, EntityID> UUIDToEntityID;
    std::unordered_map<EntityID, UUID> EntityIDToUUID;
    Hierarchy hierarchy;
    TransformSystem transformSystem;
    ScriptSystem scriptSystem;
};

template <>
struct Serialization<World>
{
    static constexpr bool has_serialize = true;
    static void Serialize(const AnyRef instance, AnyRef context, ISerializer &out);
    static void Deserialize(AnyRef instance, AnyRef context, IDeserializer &data);
};

}
