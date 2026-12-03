#include <catch2/catch_test_macros.hpp>
#include "Function/Scene/Scene.h"
#include "EngineReflGenerate.h"

using namespace Zafkiel;

namespace
{
vec3 Position(Entity entity) { return vec3(entity.GetWorldMatrix()[3]); }
void RegisterSceneTypes()
{
    static const bool initialized = [] { Reflection::RegisterEngine(); return true; }();
    (void)initialized;
}
}

TEST_CASE("Hierarchy includes entities without Transform and preserves child ordering")
{
    World world;
    auto parent = world.SpawnEntity();
    auto a = world.SpawnEntity();
    auto b = world.SpawnEntity();
    REQUIRE(a.SetParent(parent));
    REQUIRE(b.SetParent(parent));
    REQUIRE(a.SetParent(parent));
    REQUIRE(parent.GetChildren() == std::vector<Entity>{a, b});
    REQUIRE(a.GetParent() == parent);
    REQUIRE_FALSE(parent.HasComponent<TransformComponent>());
    REQUIRE(a.SetParent(Entity::null));
    REQUIRE_FALSE(a.HasParent());
    REQUIRE(parent.GetChildren() == std::vector<Entity>{b});
}

TEST_CASE("Hierarchy rejects cycles cross-World links and stale handles without mutation")
{
    World world, other;
    auto a = world.SpawnEntity();
    auto b = world.SpawnEntity();
    auto c = world.SpawnEntity();
    REQUIRE(b.SetParent(a));
    REQUIRE(c.SetParent(b));
    REQUIRE_FALSE(a.SetParent(a));
    REQUIRE_FALSE(a.SetParent(c));
    REQUIRE_FALSE(b.SetParent(other.SpawnEntity()));
    REQUIRE(b.GetParent() == a);
    auto stale = world.SpawnEntity();
    world.DestroyEntity(stale);
    auto replacement = world.SpawnEntity();
    REQUIRE_FALSE(b.SetParent(stale));
    REQUIRE_FALSE(stale.SetParent(a));
    REQUIRE_FALSE(stale);
    REQUIRE_FALSE(replacement.HasParent());
    REQUIRE(a.GetChildren() == std::vector<Entity>{b});
}

TEST_CASE("Reparent explicitly preserves local or world transforms")
{
    World world;
    auto a = world.SpawnEntity(TransformComponent{vec3(10,0,0)});
    auto b = world.SpawnEntity(TransformComponent{vec3(20,0,0)});
    auto child = world.SpawnEntity(TransformComponent{vec3(2,0,0)});
    REQUIRE(child.SetParent(a, ReparentMode::KeepLocal));
    REQUIRE(glm::length(Position(child)-vec3(12,0,0)) < 1e-5f);
    REQUIRE(child.SetParent(b, ReparentMode::KeepWorld));
    REQUIRE(glm::length(Position(child)-vec3(12,0,0)) < 1e-5f);
    REQUIRE(glm::length(child.GetComponent<TransformComponent>().position-vec3(-8,0,0)) < 1e-5f);
    REQUIRE(child.SetWorldMatrix(glm::translate(mat4(1), glm::vec3(25,0,0))));
    REQUIRE(glm::length(child.GetComponent<TransformComponent>().position-vec3(5,0,0)) < 1e-5f);
    b.GetComponent<TransformComponent>().position.x = 30; // Direct ECS write is observed.
    REQUIRE(glm::length(Position(child)-vec3(35,0,0)) < 1e-5f);
    world.DestroyEntity(b);
    REQUIRE_FALSE(child.HasParent());
    REQUIRE(glm::length(Position(child)-vec3(35,0,0)) < 1e-5f);
}

TEST_CASE("Non-spatial parent breaks spatial inheritance and component removal is safe")
{
    World world;
    auto root = world.SpawnEntity(TransformComponent{vec3(10,0,0)});
    auto group = world.SpawnEntity();
    auto child = world.SpawnEntity(TransformComponent{vec3(2,0,0)});
    REQUIRE(group.SetParent(root));
    REQUIRE(child.SetParent(group, ReparentMode::KeepLocal));
    REQUIRE(glm::length(Position(child)-vec3(2,0,0)) < 1e-5f);
    group.AddComponent(TransformComponent{vec3(3,0,0)});
    REQUIRE(glm::length(Position(child)-vec3(15,0,0)) < 1e-5f);
    group.RemoveComponent<TransformComponent>();
    REQUIRE(glm::length(Position(child)-vec3(2,0,0)) < 1e-5f);
    REQUIRE(child.GetParent() == group);
    world.DestroyEntity(group);
    REQUIRE_FALSE(child.HasParent());
    REQUIRE_FALSE(root.HasChildren());
}

TEST_CASE("Singular parent rejects KeepWorld but permits KeepLocal")
{
    World world;
    auto parent = world.SpawnEntity(TransformComponent{});
    auto child = world.SpawnEntity(TransformComponent{vec3(2,0,0)});
    parent.GetComponent<TransformComponent>().scale = vec3(0);
    REQUIRE_FALSE(child.SetParent(parent, ReparentMode::KeepWorld));
    REQUIRE_FALSE(child.HasParent());
    REQUIRE_FALSE(parent.HasChildren());
    REQUIRE(child.SetParent(parent, ReparentMode::KeepLocal));
    REQUIRE_FALSE(child.SetWorldMatrix(mat4(1)));
}

TEST_CASE("Scene persists hierarchy independently of Transform and preserves sibling order")
{
    RegisterSceneTypes();
    Scene source("{}");
    auto &world = source.GetWorld();
    auto parent = world.SpawnEntity();
    auto a = world.SpawnEntity(TransformComponent{vec3(2,0,0)});
    auto b = world.SpawnEntity();
    REQUIRE(b.SetParent(parent));
    REQUIRE(a.SetParent(parent, ReparentMode::KeepLocal));
    auto text = source.Serialize();
    YamlDeserializer data(text);
    REQUIRE(data[a.GetUUID()]["Hierarchy"]["parent"].As<UUID>() == parent.GetUUID());
    REQUIRE_FALSE(data[a.GetUUID()]["TransformComponent"]["parent"]);
    REQUIRE_FALSE(data[a.GetUUID()]["TransformComponent"]["children"]);
    Scene loaded(text);
    auto loadedParent = loaded.GetWorld().GetEntityByUUID(parent.GetUUID());
    REQUIRE_FALSE(loadedParent.HasComponent<TransformComponent>());
    auto children = loadedParent.GetChildren();
    REQUIRE(children.size() == 2);
    REQUIRE(children[0].GetUUID() == b.GetUUID());
    REQUIRE(children[1].GetUUID() == a.GetUUID());
    REQUIRE(glm::length(Position(children[1])-vec3(2,0,0)) < 1e-5f);
}

TEST_CASE("Scene loads legacy Transform relationships without applying world-space reparenting")
{
    RegisterSceneTypes();
    Scene scene(R"yaml(
1:
  TransformComponent:
    position: [10, 0, 0]
    rotation: [0, 0, 0, 1]
    scale: [1, 1, 1]
    children: [3, 2]
2:
  TransformComponent:
    position: [2, 0, 0]
    rotation: [0, 0, 0, 1]
    scale: [1, 1, 1]
    parent: 1
3:
  TransformComponent:
    position: [3, 0, 0]
    rotation: [0, 0, 0, 1]
    scale: [1, 1, 1]
    parent: 1
)yaml");
    auto parent = scene.GetWorld().GetEntityByUUID(UUID(1));
    auto children = parent.GetChildren();
    REQUIRE(children.size() == 2);
    REQUIRE(children[0].GetUUID() == UUID(3));
    REQUIRE(children[1].GetUUID() == UUID(2));
    REQUIRE(glm::length(Position(children[1])-vec3(12,0,0)) < 1e-5f);
}

TEST_CASE("Scene ignores missing parents and rejects cyclic serialized relationships")
{
    RegisterSceneTypes();
    Scene scene("1: {Hierarchy: {parent: 2}}\n2: {Hierarchy: {parent: 1}}\n3: {Hierarchy: {parent: 99}}\n");
    auto &world = scene.GetWorld();
    auto a = world.GetEntityByUUID(UUID(1));
    auto b = world.GetEntityByUUID(UUID(2));
    REQUIRE_FALSE((a.HasParent() && b.HasParent()));
    REQUIRE_FALSE(world.GetEntityByUUID(UUID(3)).HasParent());
}
