#pragma once
#include <entt/entt.hpp>
#include "Core/Base/UUID.h"

namespace Zafkiel
{

using EntityID = entt::entity;
class World;
enum class ReparentMode { KeepLocal, KeepWorld };

class Entity
{
  public:
    Entity() : registry(nullptr), handle(entt::null), uuid() {}

    Entity(EntityID handle, entt::registry &registry, UUID uuid, World *world)
        : registry(&registry), handle(handle), uuid(uuid), world(world) {}

    Entity &operator=(const Entity &other) = default;
    Entity(const Entity &other) = default;

    Entity(Entity &&other) noexcept
        : registry(other.registry), handle(other.handle), uuid(other.uuid), world(other.world)
    {
        other.registry = nullptr;
        other.handle = entt::null;
        other.uuid = 0;
        other.world = nullptr;
    }

    Entity &operator=(Entity &&other) noexcept
    {
        if (this != &other)
        {
            registry = other.registry;
            handle = other.handle;
            uuid = other.uuid;
            world = other.world;
            other.registry = nullptr;
            other.handle = entt::null;
            other.uuid = 0;
            other.world = nullptr;
        }
        return *this;
    }

    bool operator==(const Entity &other) const
    {
        return handle == other.handle && uuid == other.uuid && registry == other.registry;
    }

    operator bool() const
    {
        return handle != entt::null && uuid != 0 && registry && registry->valid(handle);
    }

    template <typename T>
    T &AddComponent(T &&component)
    {
        return registry->emplace<std::decay_t<T>>(handle, std::forward<T>(component));
    }

    template <typename T>
    T &GetComponent() const
    {
        return registry->get<T>(handle);
    }

    template <typename... Components>
    bool HasComponent() const
    {
        return registry->all_of<Components...>(handle);
    }

    template <typename T>
    void RemoveComponent()
    {
        registry->erase<T>(handle);
    }

    bool HasParent() const;

    Entity GetParent() const;

    bool SetParent(Entity parent, ReparentMode mode = ReparentMode::KeepWorld);

    bool HasChildren() const;

    std::vector<Entity> GetChildren() const;

    mat4 GetWorldMatrix() const;

    bool SetWorldMatrix(const mat4 &matrix);

    World *GetWorld() const { return world; }

    UUID GetUUID() const;

    EntityID GetHandle() const { return handle; }

    const entt::registry *GetRegistry() const { return registry; }

    static const Entity null;

  private:
    entt::registry *registry;
    EntityID handle;
    UUID uuid;
    World *world = nullptr;
};
}
