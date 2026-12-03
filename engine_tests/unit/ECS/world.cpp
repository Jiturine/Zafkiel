#include <catch2/catch_test_macros.hpp>
#include <Function/Scene/World.h>
#include <Resource/ModelAsset.h>

using namespace Zafkiel;

TEST_CASE("Imported mesh children inherit node transforms rather than preserving origin")
{
    World world;
    auto root=world.SpawnEntity(TransformComponent{});
    ModelAssetNode node;
    node.name="Parent";
    node.localTransform=glm::translate(glm::mat4(1),glm::vec3(2,5,-1));
    ModelAssetNode child;
    child.name="Mesh node";
    child.localTransform=glm::translate(glm::mat4(1),glm::vec3(0,-2,0));
    child.meshes.push_back({AssetHandle{1ull},AssetHandle{2ull}});
    node.children.push_back(child);
    world.InstantiateModelNode(node,root);
    uint32 count=0;
    world.Each<TransformComponent,MeshComponent>([&](Entity entity,TransformComponent &transform,MeshComponent &) {
        ++count;
        REQUIRE(glm::length(glm::vec3(entity.GetWorldMatrix()[3])-glm::vec3(2,3,-1))<1e-5f);
        REQUIRE(glm::length(glm::vec3(transform.GetLocalMatrix()[3]))<1e-5f);
    });
    REQUIRE(count==1);
}

namespace
{
struct ScriptCounters
{
    int created = 0;
    int updated = 0;
    int destroyed = 0;
};

class TestScriptInstance final : public ScriptInstance
{
  public:
    explicit TestScriptInstance(ScriptCounters &counters) : counters(counters) {}

    void OnCreate() override { counters.created++; }
    void OnUpdate(float) override { counters.updated++; }
    void OnDestroy() override { counters.destroyed++; }
    std::vector<ScriptFieldInfo> GetFields() const override { return {}; }
    ScriptValue GetFieldValue(const std::string &) const override { return {}; }
    bool SetFieldValue(const std::string &, const ScriptValue &) override { return false; }

  private:
    ScriptCounters &counters;
};

class TestScript final : public Script
{
  public:
    TestScript(std::string name, ScriptCounters &counters)
        : name(MoveTemp(name)), counters(counters) {}

    const std::string &GetName() const override { return name; }
    Ref<ScriptInstance> CreateInstance(UUID) override
    {
        return CreateRef<TestScriptInstance>(counters);
    }

  private:
    std::string name;
    ScriptCounters &counters;
};

class TestScriptContext final : public ScriptContext
{
  public:
    bool LoadCoreAssembly(const Path &) override { return true; }
    bool LoadAppAssembly(const Path &) override { return true; }
    Ref<Script> FindScript(const std::string &name) const override
    {
        auto it = scripts.find(name);
        return it != scripts.end() ? it->second : nullptr;
    }

    std::unordered_map<std::string, Ref<Script>> scripts;
};
}

TEST_CASE("world")
{
    struct Person
    {
        int age;
        std::string name;
    };
    struct Movement
    {
        float x, y, z;
    };
    World world;
    for (int i = 0; i < 100; i++)
    {
        auto entity = world.SpawnEntity(
            Person{1, std::format("<{}>", i)},
            Movement{1.0f * i, 2.0f * i, 3.0f * i});
        if (i % 2 == 0)
        {
            entity.RemoveComponent<Movement>();
        }
        if (i % 4 == 0)
        {
            entity.AddComponent<Movement>({1.0f * i, 2.0f * i, 3.0f * i});
        }
    }
    int cnt = 0;
    world.Each<Person, Movement>([&](Entity, Person &, Movement &) {
        cnt++;
    });
    REQUIRE(cnt == 75);
}

TEST_CASE("destroying an entity keeps world indexes and transform hierarchy consistent")
{
    World world;
    Entity parent = world.SpawnEntity(TransformComponent{});
    Entity child = world.SpawnEntity(TransformComponent{});
    const UUID parentUUID = parent.GetUUID();

    child.SetParent(parent);
    REQUIRE(child.HasParent());
    REQUIRE(parent.HasChildren());

    world.DestroyEntity(parent);

    REQUIRE_FALSE(world.HasEntity(parentUUID));
    REQUIRE_FALSE(child.HasParent());
    REQUIRE(world.HasEntity(child));
}

TEST_CASE("script system owns multiple backend-independent scripts per entity")
{
    ScriptCounters movementCounters;
    ScriptCounters healthCounters;
    auto context = CreateRef<TestScriptContext>();
    context->scripts["Movement"] = CreateRef<TestScript>("Movement", movementCounters);
    context->scripts["Health"] = CreateRef<TestScript>("Health", healthCounters);

    World world(context);
    Entity entity = world.SpawnEntity();
    ScriptSystem &scripts = world.GetScriptSystem();

    REQUIRE(scripts.AddScript(entity, "Movement"));
    REQUIRE(scripts.AddScript(entity, "Health"));
    REQUIRE(scripts.AddScript(entity, "Movement"));
    REQUIRE(scripts.GetScripts(entity.GetUUID()).size() == 2);

    scripts.OnStart();
    scripts.OnUpdate(1.0f / 60.0f);
    REQUIRE(movementCounters.created == 1);
    REQUIRE(healthCounters.created == 1);
    REQUIRE(movementCounters.updated == 1);
    REQUIRE(healthCounters.updated == 1);

    world.DestroyEntity(entity);
    REQUIRE(movementCounters.destroyed == 1);
    REQUIRE(healthCounters.destroyed == 1);
}

TEST_CASE("Worlds bind independent script contexts with identical class names")
{
    ScriptCounters editorCounters, playCounters;
    auto editor = CreateRef<TestScriptContext>();
    auto play = CreateRef<TestScriptContext>();
    editor->scripts["Probe"] = CreateRef<TestScript>("Probe", editorCounters);
    play->scripts["Probe"] = CreateRef<TestScript>("Probe", playCounters);
    WeakRef<TestScriptContext> editorLifetime(editor);
    {
        World editorWorld(editor), playWorld(play);
        editor = nullptr; // The World owns its binding, not a global active domain.
        REQUIRE(editorLifetime.IsValid());
        REQUIRE(editorWorld.GetScriptSystem().AddScript(editorWorld.SpawnEntity(), "Probe"));
        REQUIRE(playWorld.GetScriptSystem().AddScript(playWorld.SpawnEntity(), "Probe"));
        editorWorld.GetScriptSystem().OnStart();
        playWorld.GetScriptSystem().OnStart();
        playWorld.GetScriptSystem().OnUpdate(0.1f);
        REQUIRE(editorCounters.created == 1);
        REQUIRE(editorCounters.updated == 0);
        REQUIRE(playCounters.created == 1);
        REQUIRE(playCounters.updated == 1);
        editorWorld.GetScriptSystem().OnStop();
        playWorld.GetScriptSystem().OnStop();
    }
    REQUIRE_FALSE(editorLifetime.IsValid());
}
