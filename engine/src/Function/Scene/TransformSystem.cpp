#include "Function/Scene/TransformSystem.h"
#include "Function/Scene/Components.h"
#include <cmath>

namespace Zafkiel
{
mat4 TransformSystem::GetWorldMatrix(EntityID entity) const
{
    // No persistent dirty cache: direct component writes/additions/removals are
    // immediately visible. Iterate rather than recurse for deep scene trees.
    mat4 result(1.0f);
    for (auto current = entity; current != entt::null; current = hierarchy.GetParent(current))
    {
        const auto *transform = registry.try_get<TransformComponent>(current);
        if (!transform) break;
        result = transform->GetLocalMatrix() * result;
    }
    return result;
}

bool TransformSystem::ResolveLocalMatrix(EntityID parent, const mat4 &worldMatrix, mat4 &localMatrix) const
{
    localMatrix = worldMatrix;
    if (parent == entt::null || !registry.all_of<TransformComponent>(parent)) return true;
    const mat4 parentMatrix = GetWorldMatrix(parent);
    const float determinant = glm::determinant(parentMatrix);
    if (!std::isfinite(determinant) || std::abs(determinant) < 1e-8f)
    {
        Log::Error("Cannot preserve world transform under a singular parent transform");
        return false;
    }
    localMatrix = glm::inverse(parentMatrix) * worldMatrix;
    return true;
}

bool TransformSystem::SetWorldMatrix(EntityID entity, const mat4 &matrix)
{
    auto *transform = registry.try_get<TransformComponent>(entity);
    if (!transform) return false;
    mat4 local;
    if (!ResolveLocalMatrix(hierarchy.GetParent(entity), matrix, local)) return false;
    transform->SetLocalMatrix(local);
    return true;
}
}
