#pragma once
#include "Function/Render/RenderData.h"

namespace Zafkiel
{
using RenderSceneHandle = uint64;

struct RenderSceneUpdate
{
    std::vector<Renderable> upserts;
    std::vector<UUID> removed;
    std::optional<DirectionalLight> directionalLight;
    bool IsEmpty() const
    {
        return upserts.empty() && removed.empty() && !directionalLight;
    }
};

// 由 Renderer 持有，不保存逻辑 World 的引用。
class RenderScene
{
  public:
    void Apply(const RenderSceneUpdate &update);
    std::vector<Renderable> GetRenderables() const;
    const DirectionalLight &GetLight() const
    {
        return light;
    }

  private:
    std::unordered_map<UUID, Renderable> objects;
    DirectionalLight light;
};

class World;
// 在主线程扫描并比较场景数据；改绑其他 World 实例时必须调用 Reset。
class RenderSceneSync
{
  public:
    RenderSceneUpdate Capture(World &world);
    void Reset()
    {
        objects.clear();
        light.reset();
    }

  private:
    std::unordered_map<UUID, Renderable> objects;
    std::optional<DirectionalLight> light;
};

}
