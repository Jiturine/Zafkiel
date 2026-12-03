#include <catch2/catch_test_macros.hpp>
#include "Function/Render/RenderScene.h"
#include "Function/Scene/World.h"
using namespace Zafkiel;

TEST_CASE("RenderScene scanner observes direct writes hierarchy changes and removals")
{
    World world;
    RenderSceneSync sync;
    RenderScene scene;
    auto parent = world.SpawnEntity(TransformComponent{vec3(1, 0, 0)});
    auto entity = world.SpawnEntity(TransformComponent{}, MeshComponent{AssetHandle(1)},
                                    MaterialComponent{AssetHandle(2)});
    entity.SetParent(parent, ReparentMode::KeepLocal);
    auto update = sync.Capture(world);
    REQUIRE(update.upserts.size() == 1);
    scene.Apply(update);
    REQUIRE(scene.GetRenderables().front().modelMatrix[3].x == 1);
    REQUIRE(sync.Capture(world).IsEmpty());
    parent.GetComponent<TransformComponent>().position.x = 4;
    update = sync.Capture(world);
    REQUIRE(update.upserts.size() == 1);
    REQUIRE(update.upserts.front().modelMatrix[3].x == 4);
    entity.GetComponent<MaterialComponent>().material = AssetHandle(3);
    REQUIRE(sync.Capture(world).upserts.size() == 1);
    entity.RemoveComponent<MeshComponent>();
    update = sync.Capture(world);
    REQUIRE(update.removed == std::vector<UUID>{entity.GetUUID()});
    scene.Apply(update);
    REQUIRE(scene.GetRenderables().empty());
}

TEST_CASE("RenderScene scanner has no fixed object limit and reset sends complete state")
{
    World world;
    RenderSceneSync sync;
    RenderScene scene;
    for (uint32 i = 0; i < 510; ++i)
        world.SpawnEntity(TransformComponent{}, MeshComponent{AssetHandle(1)},
                          MaterialComponent{AssetHandle(2)});
    auto update = sync.Capture(world);
    REQUIRE(update.upserts.size() == 510);
    scene.Apply(update);
    REQUIRE(scene.GetRenderables().back().index == 509);
    REQUIRE(sync.Capture(world).IsEmpty());
    sync.Reset();
    REQUIRE(sync.Capture(world).upserts.size() == 510);
}

TEST_CASE("RenderScene light deltas include deletion and settings changes")
{
    World world;
    RenderSceneSync sync;
    auto light = world.SpawnEntity(LightComponent{LightType::Directional, vec3(2), 5, vec3(1, 0, 0)});
    RenderScene scene;
    auto update = sync.Capture(world);
    REQUIRE(update.directionalLight->intensity == 5);
    scene.Apply(update);
    REQUIRE(scene.GetLight().intensity == 5);
    REQUIRE(sync.Capture(world).IsEmpty());
    light.GetComponent<LightComponent>().intensity = 2;
    update = sync.Capture(world);
    REQUIRE(update.directionalLight->intensity == 2);
    world.DestroyEntity(light);
    update = sync.Capture(world);
    REQUIRE(update.directionalLight->intensity == DirectionalLight{}.intensity);
    scene.Apply(update);
    REQUIRE(scene.GetLight().intensity == DirectionalLight{}.intensity);
}
