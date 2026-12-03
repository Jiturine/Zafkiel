#include "editor/Function/Render/EditorCamera.h"
#include "Platform/Input/Input.h"

namespace Zafkiel
{
void EditorCamera::Update(float timestep)
{
    vec3 position = GetPosition();
    vec3 lookAt = GetLookAtDir();
    const vec3 up = GetUpDirection();
    if (Input::IsKeyDown(KeyCode::Q))
    {
        position += moveSpeed * timestep * up;
    }
    if (Input::IsKeyDown(KeyCode::E))
    {
        position -= moveSpeed * timestep * up;
    }
    if (Input::IsKeyDown(KeyCode::A))
    {
        vec3 right = vec3::cross(lookAt, up);
        position -= moveSpeed * timestep * right;
    }
    if (Input::IsKeyDown(KeyCode::D))
    {
        vec3 right = vec3::cross(lookAt, up);
        position += moveSpeed * timestep * right;
    }
    if (Input::IsKeyDown(KeyCode::W))
    {
        position += moveSpeed * timestep * lookAt;
    }
    if (Input::IsKeyDown(KeyCode::S))
    {
        position -= moveSpeed * timestep * lookAt;
    }
    if (Input::IsKeyDown(KeyCode::R))
    {
        lookAt = Maths::Rotate(vec4(lookAt, 1.0f), moveSpeed * 2 * timestep, up);
    }
    if (Input::IsKeyDown(KeyCode::F))
    {
        lookAt = Maths::Rotate(vec4(lookAt, 1.0f), -moveSpeed * 2 * timestep, up);
    }
    if (position != GetPosition()) SetPosition(position);
    if (lookAt != GetLookAtDir()) SetLookAtDir(lookAt, up);
}
}
