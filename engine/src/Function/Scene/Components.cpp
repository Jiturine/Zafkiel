#include "Function/Scene/Components.h"
#include <cmath>

namespace Zafkiel
{
void TransformComponent::SetLocalMatrix(const mat4 &matrix)
{
    Maths::DecomposeTransform(matrix, position, rotation, scale);
}

void TransformComponent::SetPosition(const vec3 &newPosition)
{
    position = newPosition;
}

void TransformComponent::SetRotation(const quat &newRotation)
{
    rotation = newRotation;
}

void TransformComponent::SetScale(const vec3 &newScale)
{
    scale = newScale;
}
glm::mat4 TransformComponent::GetLocalMatrix() const
{
    return glm::translate(glm::mat4(1.0f), position) *
        glm::mat4_cast(rotation) *
        glm::scale(glm::mat4(1.0f), scale);
}

void Serialization<TransformComponent>::Serialize(const AnyRef instance, AnyRef context, ISerializer &out)
{
    auto &transform = instance.As<TransformComponent>();
    out.BeginMap();
    out.Key("position").Value(transform.position);
    out.Key("rotation").Value(transform.rotation);
    out.Key("scale").Value(transform.scale);

    out.EndMap();
}

void Serialization<TransformComponent>::Deserialize(AnyRef instance, AnyRef context, IDeserializer &data)
{
    auto &transform = instance.As<TransformComponent>();
    transform.position = data["position"].As<vec3>();
    transform.rotation = data["rotation"].As<quat>();
    transform.scale = data["scale"].As<vec3>();
}

void Serialization<LightComponent>::Serialize(const AnyRef instance, AnyRef context, ISerializer &out)
{
    auto &lightComponent = instance.As<LightComponent>();
    out.BeginMap();
    out.Key("Type").Value(lightComponent.type);
    out.Key("Color").Value(lightComponent.color);
    out.Key("Intensity").Value(lightComponent.intensity);
    if (lightComponent.type == LightType::Directional)
    {
        out.Key("Direction").Value(lightComponent.direction);
    }
    else if (lightComponent.type == LightType::Point)
    {
        out.Key("Radius").Value(lightComponent.radius);
    }
    else if (lightComponent.type == LightType::Spot)
    {
        out.Key("SpotAngle").Value(lightComponent.spotAngle);
    }
    out.EndMap();
}

void Serialization<LightComponent>::Deserialize(AnyRef instance, AnyRef context, IDeserializer &data)
{
    auto &lightComponent = instance.As<LightComponent>();
    lightComponent.type = data["Type"].As<LightType>();
    lightComponent.color = data["Color"].As<vec3>();
    lightComponent.intensity = data["Intensity"].As<float>();
    if (lightComponent.type == LightType::Directional)
    {
        lightComponent.direction = data["Direction"].As<vec3>();
    }
    else if (lightComponent.type == LightType::Point)
    {
        lightComponent.radius = data["Radius"].As<float>();
    }
    else if (lightComponent.type == LightType::Spot)
    {
        lightComponent.spotAngle = data["SpotAngle"].As<float>();
    }
}

bool CameraComponent::UpdateCamera(Camera &camera, const mat4 &worldMatrix,
                                  uint32 viewportWidth, uint32 viewportHeight) const
{
    const bool validProjection = projectionType == CameraProjectionType::Orthographic
        ? std::isfinite(orthographicSize) && orthographicSize > 0 &&
          std::isfinite(orthographicNear) && std::isfinite(orthographicFar) && orthographicNear < orthographicFar
        : projectionType == CameraProjectionType::Perspective &&
          std::isfinite(perspectiveFOV) && perspectiveFOV > 0 && perspectiveFOV < 180 &&
          std::isfinite(perspectiveNear) && std::isfinite(perspectiveFar) &&
          perspectiveNear > 0 && perspectiveNear < perspectiveFar;
    if (!validProjection)
    {
        Log::Error("Invalid CameraComponent projection settings");
        return false;
    }
    for (uint32 column = 0; column < 4; ++column)
        for (uint32 row = 0; row < 4; ++row)
            if (!std::isfinite(worldMatrix[column][row]))
            {
                Log::Error("Camera world transform must be finite");
                return false;
            }
    const glm::vec3 forward = -glm::vec3(worldMatrix[2]), up = glm::vec3(worldMatrix[1]);
    const float forwardLength = glm::length(forward), upLength = glm::length(up);
    if (!std::isfinite(forwardLength) || !std::isfinite(upLength) || forwardLength < 1e-6f || upLength < 1e-6f ||
        glm::length(glm::cross(forward / forwardLength, up / upLength)) < 1e-6f ||
        std::abs(worldMatrix[0][3]) > 1e-6f || std::abs(worldMatrix[1][3]) > 1e-6f ||
        std::abs(worldMatrix[2][3]) > 1e-6f || std::abs(worldMatrix[3][3] - 1) > 1e-6f)
    {
        Log::Error("Cannot derive camera orientation from this world transform");
        return false;
    }
    // 全部校验通过后才修改目标 Camera，失败时保留上一份有效状态。
    camera.SetPosition(vec3(worldMatrix[3]));
    camera.SetLookAtDir(vec3(forward / forwardLength), vec3(up / upLength));
    if (viewportWidth && viewportHeight)
    {
        if (projectionType == CameraProjectionType::Perspective)
            camera.SetPerspective(perspectiveFOV, perspectiveNear, perspectiveFar);
        else
            camera.SetOrthographic(orthographicSize, orthographicNear, orthographicFar);
    }
    camera.SetViewportSize(viewportWidth, viewportHeight);
    return true;
}

void Serialization<CameraComponent>::Serialize(const AnyRef instance, AnyRef context, ISerializer &out)
{
    const auto &camera = instance.As<CameraComponent>();
    out.BeginMap();
    out.Key("projectionType").Value(camera.projectionType);
    out.Key("orthographicSize").Value(camera.orthographicSize);
    out.Key("orthographicNear").Value(camera.orthographicNear);
    out.Key("orthographicFar").Value(camera.orthographicFar);
    out.Key("perspectiveFOV").Value(camera.perspectiveFOV);
    out.Key("perspectiveNear").Value(camera.perspectiveNear);
    out.Key("perspectiveFar").Value(camera.perspectiveFar);
    out.Key("isMainCamera").Value(camera.isMainCamera);
    out.EndMap();
}

void Serialization<CameraComponent>::Deserialize(AnyRef instance, AnyRef context, IDeserializer &data)
{
    auto &camera = instance.As<CameraComponent>();
    camera = {};
    // 新字段缺失时保留组件默认值，允许旧场景或手写的最小相机配置继续加载。
    if (data["projectionType"]) camera.projectionType = data["projectionType"].As<CameraProjectionType>();
    if (data["orthographicSize"]) camera.orthographicSize = data["orthographicSize"].As<float>();
    if (data["orthographicNear"]) camera.orthographicNear = data["orthographicNear"].As<float>();
    if (data["orthographicFar"]) camera.orthographicFar = data["orthographicFar"].As<float>();
    if (data["perspectiveFOV"]) camera.perspectiveFOV = data["perspectiveFOV"].As<float>();
    if (data["perspectiveNear"]) camera.perspectiveNear = data["perspectiveNear"].As<float>();
    if (data["perspectiveFar"]) camera.perspectiveFar = data["perspectiveFar"].As<float>();
    if (data["isMainCamera"]) camera.isMainCamera = data["isMainCamera"].As<bool>();
}

}
