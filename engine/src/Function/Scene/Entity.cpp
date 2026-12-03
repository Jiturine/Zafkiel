#include "Function/Scene/Entity.h"
#include "Function/Scene/World.h"

namespace Zafkiel
{

const Entity Entity::null;

bool Entity::HasParent() const
{
    return bool(GetParent());
}

Entity Entity::GetParent() const
{
    return world ? world->GetParent(*this) : Entity::null;
}

bool Entity::HasChildren() const
{
    return world && world->HasEntity(*this) && !world->GetHierarchy().GetChildren(handle).empty();
}

std::vector<Entity> Entity::GetChildren() const
{
    return world ? world->GetChildren(*this) : std::vector<Entity>{};
}

bool Entity::SetParent(Entity parent, ReparentMode mode)
{
    return world && world->SetParent(*this, parent, mode);
}

mat4 Entity::GetWorldMatrix() const
{
    return world ? world->GetWorldMatrix(*this) : mat4(1.0f);
}

bool Entity::SetWorldMatrix(const mat4 &matrix)
{
    return world && world->SetWorldMatrix(*this, matrix);
}

UUID Entity::GetUUID() const
{
    return uuid;
}
}
