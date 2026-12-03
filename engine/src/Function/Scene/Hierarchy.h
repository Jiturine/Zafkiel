#pragma once
#include "Function/Scene/Entity.h"
#include <span>
#include <unordered_map>
#include <vector>

namespace Zafkiel
{
class World;

class Hierarchy
{
  public:
    bool Contains(EntityID entity) const { return nodes.contains(entity); }
    EntityID GetParent(EntityID entity) const;
    std::span<const EntityID> GetChildren(EntityID entity) const;

  private:
    friend class World;
    struct Node
    {
        EntityID parent = entt::null;
        std::vector<EntityID> children;
    };
    void AddEntity(EntityID entity);
    bool CanReparent(EntityID entity, EntityID parent) const;
    bool Reparent(EntityID entity, EntityID parent);
    void RemoveEntity(EntityID entity);
    std::unordered_map<EntityID, Node> nodes;
};
}
