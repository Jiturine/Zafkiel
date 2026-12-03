#pragma once
#include "Core/Meta/Reflection/Refl.h"
#include "Core/Meta/Serializer/CustomSerialize.h"
#include "Core/Base/UUID.h"
#include "Resource/Asset.h"
#include "Function/Render/Camera.h"

namespace Zafkiel
{
struct [[refl]] TransformComponent
{
    vec3 position = vec3(0.0f);
    quat rotation = quat(1.0f, 0.0f, 0.0f, 0.0f);
    vec3 scale = vec3(1.0f);

    TransformComponent() = default;
    TransformComponent(vec3 pos, quat rot = quat(1.0f, 0.0f, 0.0f, 0.0f), vec3 scale = vec3(1.0f))
        : position(pos), rotation(rot), scale(scale) {}

    void SetLocalMatrix(const mat4 &matrix);
    void SetPosition(const vec3 &newPosition);
    void SetRotation(const quat &newRotation);
    void SetScale(const vec3 &newScale);

    glm::mat4 GetLocalMatrix() const;

};

template <>
struct Serialization<TransformComponent>
{
    static constexpr bool has_serialize = true;
    static void Serialize(const AnyRef instance, AnyRef context, ISerializer &out);
    static void Deserialize(AnyRef instance, AnyRef context, IDeserializer &data);
};

struct [[refl]] TagComponent
{
    std::string name;
    std::string tag;
};

struct [[refl]] SpriteRendererComponent
{
    vec4 color;
    AssetHandle texture;
};

struct [[refl]] MeshComponent
{
    AssetHandle mesh;
};

struct [[refl]] MaterialComponent
{
    AssetHandle material;
};

enum class [[refl]] LightType
{
    Directional,
    Point,
    Spot
};

struct [[refl]] LightComponent
{
    LightType type = LightType::Directional;

    vec3 color = vec3(1.0f);
    float intensity = 1.0f;

    // 方向光
    vec3 direction = vec3(0.0f, -1.0f, 0.0f);

    // 点光/聚光灯
    float radius = 10.0f; // 衰减范围

    // 聚光灯特有
    float spotAngle = glm::radians(30.0f);
};

template <>
struct Serialization<LightComponent>
{
    static constexpr bool has_serialize = true;
    static void Serialize(const AnyRef instance, AnyRef context, ISerializer &out);
    static void Deserialize(AnyRef instance, AnyRef context, IDeserializer &data);
};

// 只保存场景中的相机设置；姿态来自实体世界变换，输出尺寸来自实际视口。
struct [[refl]] CameraComponent
{
    float orthographicSize = 10.0f;
    float orthographicNear = -1.0f, orthographicFar = 1.0f;

    float perspectiveFOV = 45.0f;
    float perspectiveNear = 0.3f, perspectiveFar = 1000.0f;

    CameraProjectionType projectionType = CameraProjectionType::Orthographic;

    bool isMainCamera = false;

    // 更新已有 Camera，保留其身份及历史；局部 -Z 为观察方向，+Y 为上方，忽略缩放。
    bool UpdateCamera(Camera &camera, const mat4 &worldMatrix, uint32 viewportWidth, uint32 viewportHeight) const;
};

template <>
struct Serialization<CameraComponent>
{
    static constexpr bool has_serialize = true;
    static void Serialize(const AnyRef instance, AnyRef context, ISerializer &out);
    static void Deserialize(AnyRef instance, AnyRef context, IDeserializer &data);
};

using ComponentList = std::tuple<TransformComponent, TagComponent, SpriteRendererComponent, MeshComponent, MaterialComponent, LightComponent, CameraComponent>;

}
