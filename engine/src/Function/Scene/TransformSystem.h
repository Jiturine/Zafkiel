#pragma once
#include "Function/Scene/Hierarchy.h"

namespace Zafkiel
{

class TransformSystem
{
  public:
    TransformSystem(entt::registry &registry, const Hierarchy &hierarchy)
        : registry(registry), hierarchy(hierarchy) {}
    mat4 GetWorldMatrix(EntityID entity) const;
    bool SetWorldMatrix(EntityID entity, const mat4 &matrix);
    bool ResolveLocalMatrix(EntityID parent, const mat4 &worldMatrix, mat4 &localMatrix) const;

  private:
    entt::registry &registry;
    const Hierarchy &hierarchy;
};
}
