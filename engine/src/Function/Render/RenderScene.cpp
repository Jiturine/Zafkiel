#include "Function/Render/RenderScene.h"
#include "Function/Scene/World.h"

namespace Zafkiel
{
namespace
{
bool Same(const Renderable &a, const Renderable &b)
{
    return a.entityID == b.entityID && a.modelMatrix == b.modelMatrix &&
           a.meshAssetHandle == b.meshAssetHandle && a.materialAssetHandle == b.materialAssetHandle;
}
bool Same(const DirectionalLight &a, const DirectionalLight &b)
{
    return a.direction == b.direction && a.color == b.color && a.intensity == b.intensity;
}
} // 匿名命名空间
void RenderScene::Apply(const RenderSceneUpdate &update)
{
    for (auto id : update.removed)
        objects.erase(id);
    for (const auto &object : update.upserts)
        objects.insert_or_assign(object.uuid, object);
    if (update.directionalLight)
        light = *update.directionalLight;
}
std::vector<Renderable> RenderScene::GetRenderables() const
{
    std::vector<Renderable> result;
    result.reserve(objects.size());
    for (const auto &[id, object] : objects)
        result.push_back(object);
    std::sort(result.begin(), result.end(),
              [](const auto &a, const auto &b) { return uint64(a.uuid) < uint64(b.uuid); });
    for (uint32 i = 0; i < result.size(); ++i)
        result[i].index = i;
    return result;
}
RenderSceneUpdate RenderSceneSync::Capture(World &world)
{
    RenderSceneUpdate update;
    std::unordered_map<UUID, Renderable> current;
    world.Each<TransformComponent, MeshComponent, MaterialComponent>(
        [&](Entity entity, auto &, MeshComponent &mesh, MaterialComponent &material) {
            Renderable object{0,         entity.GetHandle(), entity.GetWorldMatrix(),
                              mesh.mesh, material.material,  entity.GetUUID()};
            auto old = objects.find(object.uuid);
            if (old == objects.end() || !Same(old->second, object))
                update.upserts.push_back(object);
            current.emplace(object.uuid, object);
        });
    for (const auto &[id, object] : objects)
        if (!current.contains(id))
            update.removed.push_back(id);
    objects = MoveTemp(current);
    DirectionalLight newLight;
    uint64 first = std::numeric_limits<uint64>::max();
    world.Each<LightComponent>([&](Entity entity, LightComponent &source) {
        if (source.type != LightType::Directional || uint64(entity.GetUUID()) >= first)
            return;
        first = uint64(entity.GetUUID());
        const float length = glm::length(glm::vec3(source.direction));
        newLight = {length > 1e-5f ? vec3(source.direction / length) : DirectionalLight{}.direction,
                    vec3(glm::max(glm::vec3(source.color), glm::vec3(0))), std::max(source.intensity, 0.0f)};
    });
    if (!light || !Same(*light, newLight))
        update.directionalLight = newLight;
    light = newLight;
    return update;
}
}
