#include <catch2/catch_test_macros.hpp>
#include "Function/Scene/Scene.h"
#include "EngineReflGenerate.h"

using namespace Zafkiel;

namespace
{
void RegisterCameraTypes()
{
    static const bool initialized = [] { Reflection::RegisterEngine(); return true; }();
    (void)initialized;
}

void RequireMatrixNear(const mat4 &actual, const mat4 &expected)
{
    for (uint32 column = 0; column < 4; ++column)
        REQUIRE(glm::length(actual[column] - expected[column]) < 1e-5f);
}
}

TEST_CASE("CameraComponent applies projection to an existing camera without replacing its identity")
{
    CameraComponent component;
    Camera camera;
    const auto id = camera.GetID();
    camera.MarkCut();
    REQUIRE_FALSE(component.isMainCamera);
    REQUIRE(component.UpdateCamera(camera, mat4(1), 1600, 900));
    REQUIRE(camera.GetProjectionType() == CameraProjectionType::Orthographic);
    RequireMatrixNear(camera.GetProjectionMatrix(), glm::ortho(-80.0f/9, 80.0f/9, -5.0f, 5.0f, -1.0f, 1.0f));
    REQUIRE(camera.GetLookAtDir() == vec3(0, 0, -1));
    component.projectionType = CameraProjectionType::Perspective;
    component.perspectiveFOV = 60;
    component.perspectiveNear = 0.2f;
    component.perspectiveFar = 500;
    REQUIRE(component.UpdateCamera(camera, mat4(1), 800, 600));
    RequireMatrixNear(camera.GetProjectionMatrix(), Maths::Perspective(60, 4.0f/3, 0.2f, 500));
    REQUIRE(camera.GetID() == id);
    REQUIRE(camera.GetCutRevision() == 1);
    const auto projection = camera.GetProjectionMatrix();
    REQUIRE(component.UpdateCamera(camera, mat4(1), 0, 0));
    REQUIRE(camera.GetViewportWidth() == 0);
    REQUIRE(camera.GetProjectionMatrix() == projection);
    REQUIRE(component.UpdateCamera(camera, mat4(1), 800, 600));
    REQUIRE(camera.GetProjectionMatrix() == projection);
}

TEST_CASE("CameraComponent follows parent world transforms and does not scale the camera view")
{
    World world;
    const quat rotation = glm::angleAxis(glm::radians(60.0f), glm::vec3(0, 1, 0));
    auto parent = world.SpawnEntity(TransformComponent{vec3(3, 4, 5), rotation, vec3(2)});
    auto entity = world.SpawnEntity(TransformComponent{vec3(0, 0, 2)}, CameraComponent{});
    REQUIRE(entity.SetParent(parent, ReparentMode::KeepLocal));
    Camera camera;
    const auto &component = entity.GetComponent<CameraComponent>();
    REQUIRE(component.UpdateCamera(camera, entity.GetWorldMatrix(), 800, 600));
    const auto expectedPosition = vec3(entity.GetWorldMatrix()[3]);
    const vec3 expectedDirection = rotation * glm::vec3(0, 0, -1);
    REQUIRE(glm::length(glm::vec3(camera.GetPosition() - expectedPosition)) < 1e-5f);
    REQUIRE(glm::length(glm::vec3(camera.GetLookAtDir() - expectedDirection)) < 1e-5f);
    RequireMatrixNear(camera.GetViewMatrix(), Maths::LookAt(expectedPosition, expectedPosition + expectedDirection, vec3(0, 1, 0)));
    parent.GetComponent<TransformComponent>().position.x += 5;
    REQUIRE(component.UpdateCamera(camera, entity.GetWorldMatrix(), 800, 600));
    REQUIRE(std::abs(camera.GetPosition().x - expectedPosition.x - 5) < 1e-5f);
}

TEST_CASE("CameraComponent rejects invalid projection and transforms without changing the target")
{
    Camera camera;
    const auto view = camera.GetViewMatrix(), projection = camera.GetProjectionMatrix();
    CameraComponent component;
    auto reject = [&] {
        REQUIRE_FALSE(component.UpdateCamera(camera, glm::translate(mat4(1), glm::vec3(1)), 800, 600));
        REQUIRE(camera.GetViewMatrix() == view);
        REQUIRE(camera.GetProjectionMatrix() == projection);
        REQUIRE(camera.GetViewportWidth() == 1);
    };
    component.orthographicSize = 0;
    reject();
    component.orthographicSize = 10;
    component.orthographicFar = component.orthographicNear;
    reject();
    component = {};
    component.projectionType = CameraProjectionType::Perspective;
    component.perspectiveFOV = 180;
    reject();
    component.perspectiveFOV = 45;
    component.perspectiveNear = 0;
    reject();
    component.perspectiveNear = 0.1f;
    component.perspectiveFar = std::numeric_limits<float>::infinity();
    reject();
    component = {};
    REQUIRE_FALSE(component.UpdateCamera(camera, glm::scale(mat4(1), glm::vec3(0)), 800, 600));
    auto invalid = mat4(1);
    invalid[3][0] = std::numeric_limits<float>::quiet_NaN();
    REQUIRE_FALSE(component.UpdateCamera(camera, invalid, 800, 600));
    REQUIRE(camera.GetViewMatrix() == view);
    REQUIRE(camera.GetProjectionMatrix() == projection);
}

TEST_CASE("Scene round trips camera projection settings and main camera selection")
{
    RegisterCameraTypes();
    Scene scene("{}");
    CameraComponent component;
    component.projectionType = CameraProjectionType::Perspective;
    component.perspectiveFOV = 65;
    component.perspectiveNear = 0.25f;
    component.perspectiveFar = 700;
    component.orthographicSize = 22;
    component.orthographicNear = -7;
    component.orthographicFar = 20;
    component.isMainCamera = true;
    auto entity = scene.GetWorld().SpawnEntity(TransformComponent{vec3(1, 2, 3)}, CameraComponent(component));
    const auto text = scene.Serialize();
    Scene loaded(text);
    auto restored = loaded.GetWorld().GetEntityByUUID(entity.GetUUID());
    const auto &actual = restored.GetComponent<CameraComponent>();
    REQUIRE(actual.projectionType == component.projectionType);
    REQUIRE(actual.perspectiveFOV == component.perspectiveFOV);
    REQUIRE(actual.perspectiveNear == component.perspectiveNear);
    REQUIRE(actual.perspectiveFar == component.perspectiveFar);
    REQUIRE(actual.orthographicSize == component.orthographicSize);
    REQUIRE(actual.orthographicNear == component.orthographicNear);
    REQUIRE(actual.orthographicFar == component.orthographicFar);
    REQUIRE(actual.isMainCamera);
    YamlDeserializer data(text);
    REQUIRE_FALSE(data[entity.GetUUID()]["CameraComponent"]["viewportWidth"]);
    REQUIRE_FALSE(data[entity.GetUUID()]["CameraComponent"]["lookAt"]);
}

TEST_CASE("CameraComponent deserialization preserves defaults for missing settings")
{
    RegisterCameraTypes();
    const auto component = Deserialize<CameraComponent>("isMainCamera: true");
    REQUIRE(component.isMainCamera);
    REQUIRE(component.projectionType == CameraProjectionType::Orthographic);
    REQUIRE(component.orthographicSize == 10);
    REQUIRE(component.orthographicNear == -1);
    REQUIRE(component.orthographicFar == 1);
    REQUIRE(component.perspectiveFOV == 45);
    REQUIRE(component.perspectiveNear == 0.3f);
    REQUIRE(component.perspectiveFar == 1000);
}

TEST_CASE("Logical orthographic and perspective cameras preserve world up on both graphics APIs")
{
    const auto previous = Maths::GetAPI();
    for (auto api : {GraphicsAPI::OpenGL, GraphicsAPI::Vulkan})
    {
        Maths::SetAPI(api);
        Camera camera;
        camera.SetOrthographic(10, 0.1f, 100);
        REQUIRE((camera.GetProjectionMatrix() * vec4(0, 1, -2, 1)).y > 0);
        camera.SetPerspective(45, 0.1f, 100);
        REQUIRE((camera.GetProjectionMatrix() * vec4(0, 1, -2, 1)).y > 0);
    }
    Maths::SetAPI(previous);
}
