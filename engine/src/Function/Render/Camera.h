#pragma once
#include "Core/Maths/Maths.h"

namespace Zafkiel
{
using CameraID = uint64;

enum class [[refl]] CameraProjectionType
{
    Orthographic,
    Perspective
};

class Camera
{
  public:
    Camera();
    virtual ~Camera() = default;

    // 复制保留身份和当前状态，用于跨线程快照；独立视图应构造独立 Camera。
    Camera(const Camera &) = default;
    Camera &operator=(const Camera &) = default;
    CameraID GetID() const { return id; }

    void SetPosition(const vec3 &position);
    void SetLookAtDir(const vec3 &direction, const vec3 &up = vec3(0, 1, 0));
    const vec3 &GetPosition() const { return position; }
    const vec3 &GetLookAtDir() const { return lookAt; }
    const vec3 &GetUpDirection() const { return up; }
    const mat4 &GetViewMatrix() const { return viewMatrix; }

    // 明确发生跳切时递增；普通移动不改变它，也不在 Camera 中保存任何算法历史。
    void MarkCut() { ++cutRevision; }
    uint64 GetCutRevision() const { return cutRevision; }

    void SetOrthographic(float size, float nearClip, float farClip);
    void SetPerspective(float verticalFOV, float nearClip, float farClip);
    // 零尺寸表示暂停输出，仍保留最后一个有效的宽高比和投影矩阵。
    void SetViewportSize(uint32 width, uint32 height);
    uint32 GetViewportWidth() const { return viewportWidth; }
    uint32 GetViewportHeight() const { return viewportHeight; }

    CameraProjectionType GetProjectionType() const { return projectionType; }
    void SetProjectionType(CameraProjectionType type)
    {
        projectionType = type;
        RecalculateProjection();
    }

    float GetPerspectiveVerticalFOV() const { return perspectiveFOV; }
    void SetPerspectiveVerticalFOV(float fov)
    {
        perspectiveFOV = fov;
        RecalculateProjection();
    }
    float GetPerspectiveNearClip() const { return perspectiveNear; }
    float GetPerspectiveFarClip() const { return perspectiveFar; }

    void SetPerspectiveNearClip(float nearClip)
    {
        perspectiveNear = nearClip;
        RecalculateProjection();
    }
    void SetPerspectiveFarClip(float farClip)
    {
        perspectiveFar = farClip;
        RecalculateProjection();
    }

    float GetOrthographicSize() const { return orthographicSize; }
    void SetOrthographicSize(float size)
    {
        orthographicSize = size;
        RecalculateProjection();
    }

    float GetOrthographicNearClip() const { return orthographicNear; }
    float GetOrthographicFarClip() const { return orthographicFar; }

    void SetOrthographicNearClip(float nearClip)
    {
        orthographicNear = nearClip;
        RecalculateProjection();
    }
    void SetOrthographicFarClip(float farClip)
    {
        orthographicFar = farClip;
        RecalculateProjection();
    }
    const mat4 &GetProjectionMatrix() const { return projectionMatrix; }

  private:
    void RecalculateView();
    void RecalculateProjection();
    CameraID id = 0;
    uint64 cutRevision = 0;
    vec3 position = vec3(0);
    vec3 lookAt = vec3(0, 0, 1);
    vec3 up = vec3(0, 1, 0);
    mat4 viewMatrix = mat4(1);
    mat4 projectionMatrix = mat4(1);
    uint32 viewportWidth = 1, viewportHeight = 1;

    float orthographicSize = 10.0f;
    float orthographicNear = -1.0f, orthographicFar = 1.0f;
    float aspectRatio = 1.0f;

    float perspectiveFOV = 45.0f;
    float perspectiveNear = 0.3f, perspectiveFar = 1000.0f;

    CameraProjectionType projectionType = CameraProjectionType::Orthographic;
};
}
