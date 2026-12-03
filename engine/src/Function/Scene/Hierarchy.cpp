#include "Function/Scene/Hierarchy.h"

namespace Zafkiel
{
EntityID Hierarchy::GetParent(EntityID entity) const
{
    auto it = nodes.find(entity);
    return it == nodes.end() ? entt::null : it->second.parent;
}

std::span<const EntityID> Hierarchy::GetChildren(EntityID entity) const
{
    auto it = nodes.find(entity);
    return it == nodes.end() ? std::span<const EntityID>{} : it->second.children;
}

void Hierarchy::AddEntity(EntityID entity) { nodes.try_emplace(entity); }

bool Hierarchy::CanReparent(EntityID entity, EntityID parent) const
{
    if (!Contains(entity) || (parent != entt::null && !Contains(parent))) return false;
    for (auto ancestor = parent; ancestor != entt::null; ancestor = GetParent(ancestor))
        if (ancestor == entity) return false;
    return true;
}

bool Hierarchy::Reparent(EntityID entity, EntityID parent)
{
    if (!CanReparent(entity, parent)) return false;
    Node &node = nodes.at(entity);
    if (node.parent == parent) return true;
    if (node.parent != entt::null) std::erase(nodes.at(node.parent).children, entity);
    node.parent = parent;
    if (parent != entt::null) nodes.at(parent).children.push_back(entity);
    return true;
}

void Hierarchy::RemoveEntity(EntityID entity)
{
    auto it = nodes.find(entity);
    if (it == nodes.end()) return;
    if (it->second.parent != entt::null)
        std::erase(nodes.at(it->second.parent).children, entity);
    for (auto child : it->second.children) nodes.at(child).parent = entt::null;
    nodes.erase(it);
}
}
