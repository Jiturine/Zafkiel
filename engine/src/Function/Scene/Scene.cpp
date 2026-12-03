#include "Function/Scene/Scene.h"
#include "Function/Scene/Components.h"

template <typename... T, typename Func>
void for_each_type(std::tuple<T...>, Func &&f)
{
    (f.template operator()<T>(), ...);
}

namespace Zafkiel
{
std::string Scene::Serialize() const
{
    YamlSerializer out;
    out.BeginMap();
    for (auto entity : world.AllEntities())
    {
        UUID uuid = entity.GetUUID();
        out.Key(uuid).BeginMap();

        out.Key("Hierarchy").BeginMap();
        if (Entity parent = entity.GetParent())
        {
            out.Key("parent").Value(parent.GetUUID());
            const auto siblings = parent.GetChildren();
            out.Key("order").Value(static_cast<uint32>(std::ranges::find(siblings, entity) - siblings.begin()));
        }
        out.EndMap();

        for_each_type(ComponentList{}, [&entity, &out]<typename T>() {
            if (entity.HasComponent<T>())
            {
                out.Key(GetType<T>()->GetName());
                const T &component = entity.GetComponent<T>();
                out.Value(component);
            }
        });

        if (!world.GetScriptSystem().GetScripts(entity.GetUUID()).empty())
        {
            out.Key("Scripts");
            world.GetScriptSystem().SerializeEntity(entity.GetUUID(), out);
        }

        out.EndMap();
    }
    out.EndMap();
    return out.c_str();
}

void Scene::Deserialize(const std::string &str)
{
    YamlDeserializer data(str);
    for (auto &item : data.MapItems())
    {
        UUID uuid = item.first.As<UUID>();
        world.SpawnEntityWithUUID(uuid);
    }

    for (auto &item : data.MapItems())
    {
        UUID uuid = item.first.As<UUID>();
        Entity entity = world.GetEntityByUUID(uuid);
        auto &componentData = data[uuid];
        for_each_type(ComponentList{}, [&]<typename T>() {
            const Type *componentType = GetType<T>();

            if (componentData[componentType->GetName()])
            {
                T component;
                component = componentData[componentType->GetName()].As<T>(world);
                entity.AddComponent(MoveTemp(component));
            }
        });
    }

    // All identities/components exist before relationships or scripts resolve them.
    struct Link { Entity child; UUID parent; uint32 order; };
    std::vector<Link> links;
    for (auto &item : data.MapItems())
    {
        Entity entity = world.GetEntityByUUID(item.first.As<UUID>());
        const auto &record = item.second;
        const auto &hierarchy = record["Hierarchy"];
        const auto &legacy = record["TransformComponent"];
        const auto &parent = hierarchy ? hierarchy["parent"] : legacy["parent"];
        if (parent && parent.As<uint64_t>() != 0)
        {
            UUID parentUUID = parent.As<UUID>();
            uint32 order = hierarchy && hierarchy["order"] ? hierarchy["order"].As<uint32>() : 0;
            // Legacy children lists determine sibling order, not ownership.
            if (!hierarchy && data[parentUUID]["TransformComponent"]["children"])
            {
                const auto &siblings = data[parentUUID]["TransformComponent"]["children"];
                for (size_t i=0; i<siblings.Size(); ++i)
                    if (siblings[i].As<UUID>() == entity.GetUUID()) order = static_cast<uint32>(i);
            }
            links.push_back({entity, parentUUID, order});
        }
    }
    std::stable_sort(links.begin(), links.end(), [](const Link &a, const Link &b) { return a.order < b.order; });
    for (const auto &link : links)
    {
        if (!world.HasEntity(link.parent))
        {
            Log::Error("Ignoring missing scene parent UUID: {}", static_cast<uint64_t>(link.parent));
            continue;
        }
        world.SetParent(link.child, world.GetEntityByUUID(link.parent), ReparentMode::KeepLocal);
    }
    // Accept old files that only recorded a parent's children. An explicit
    // child's parent (including a new-schema root) always takes precedence.
    for (auto &item : data.MapItems())
    {
        const auto &children = item.second["TransformComponent"]["children"];
        if (!children) continue;
        Entity parent = world.GetEntityByUUID(item.first.As<UUID>());
        for (size_t i=0; i<children.Size(); ++i)
        {
            UUID childUUID = children[i].As<UUID>();
            if (!world.HasEntity(childUUID)) continue;
            const auto &childRecord = data[childUUID];
            if (childRecord["Hierarchy"] || childRecord["TransformComponent"]["parent"]) continue;
            world.SetParent(world.GetEntityByUUID(childUUID), parent, ReparentMode::KeepLocal);
        }
    }
    for (auto &item : data.MapItems())
        if (item.second["Scripts"])
            world.GetScriptSystem().DeserializeEntity(world.GetEntityByUUID(item.first.As<UUID>()), item.second["Scripts"]);
}

}
