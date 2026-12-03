#include "Function/Render/Camera.h"
#include "Core/Log/Log.h"
#include <atomic>
#include <cmath>

namespace Zafkiel
{
namespace
{
bool IsFinite(const vec3 &value)
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}
} // 匿名命名空间

Camera::Camera()
{
    static std::atomic<CameraID> nextID{1};
    id = nextID.fetch_add(1, std::memory_order_relaxed);
    RecalculateView();
    RecalculateProjection();
}

void Camera::SetPosition(const vec3 &newPosition)
{
    if (!IsFinite(newPosition))
    {
        Log::Error("Camera position must be finite");
        return;
    }
    position = newPosition;
    RecalculateView();
}

void Camera::SetLookAtDir(const vec3 &direction, const vec3 &upDirection)
{
    // 静止时不重复归一化，避免浮点末位变化破坏时序算法对相机静止的判断。
    if (direction == lookAt && upDirection == up)
        return;
    const float directionLength = glm::length(glm::vec3(direction));
    const float upLength = glm::length(glm::vec3(upDirection));
    if (!IsFinite(direction) || !IsFinite(upDirection) || !std::isfinite(directionLength) ||
        !std::isfinite(upLength) || directionLength < 1e-6f || upLength < 1e-6f)
    {
        Log::Error("Camera direction and up vector must be finite and nonzero");
        return;
    }
    const glm::vec3 normalizedDirection = glm::vec3(direction) / directionLength;
    const glm::vec3 normalizedUp = glm::vec3(upDirection) / upLength;
    if (glm::length(glm::cross(normalizedDirection, normalizedUp)) < 1e-6f)
    {
        Log::Error("Camera direction and up vector must not be parallel");
        return;
    }
    lookAt = normalizedDirection;
    up = normalizedUp;
    RecalculateView();
}

void Camera::RecalculateView()
{
    viewMatrix = Maths::LookAt(position, position + lookAt, up);
}

void Camera::SetOrthographic(float size, float nearClip, float farClip)
{
    projectionType = CameraProjectionType::Orthographic;
    orthographicSize = size;
    orthographicNear = nearClip;
    orthographicFar = farClip;
    RecalculateProjection();
}
void Camera::SetPerspective(float verticalFOV, float nearClip, float farClip)
{
    projectionType = CameraProjectionType::Perspective;
    perspectiveFOV = verticalFOV;
    perspectiveNear = nearClip;
    perspectiveFar = farClip;
    RecalculateProjection();
}
void Camera::SetViewportSize(uint32 width, uint32 height)
{
    viewportWidth = width;
    viewportHeight = height;
    if (!width || !height)
        return;
    aspectRatio = (float)width / (float)height;
    RecalculateProjection();
}
void Camera::RecalculateProjection()
{
    if (projectionType == CameraProjectionType::Perspective)
    {
        projectionMatrix = Maths::Perspective(perspectiveFOV, aspectRatio, perspectiveNear, perspectiveFar);
    }
    else if (projectionType == CameraProjectionType::Orthographic)
    {
        float left = -aspectRatio * orthographicSize * 0.5f;
        float right = aspectRatio * orthographicSize * 0.5f;
        float bottom = -orthographicSize * 0.5f;
        float top = orthographicSize * 0.5f;
        // 逻辑相机始终保持世界 Y 向上；Maths::Ortho 的 UI 像素坐标约定不适用于这里。
        projectionMatrix = Maths::GetAPI() == GraphicsAPI::Vulkan
            ? glm::orthoZO(left, right, bottom, top, orthographicNear, orthographicFar)
            : glm::ortho(left, right, bottom, top, orthographicNear, orthographicFar);
    }
}
}
