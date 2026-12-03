#pragma once
#include "Function/RHI/RHI.h"
#include "Core/Application/Application.h"
#include "Function/RenderGraph/RenderGraphResourcePool.h"
#include "Function/Render/Mesh.h"
#include "Function/Render/Material.h"
#include "Function/Render/Camera.h"
#include "Function/Render/RenderScene.h"
#include "Function/Render/RenderPipeline.h"
#include "Function/RenderGraph/RenderGraph.h"

#include "Resource/Asset.h"
#include <thread>

namespace Zafkiel
{
class PlatformWindow;
class MaterialAsset;
class MeshAsset;
class Texture2DAsset;
class FontAsset;

class Renderer : public Singleton<Renderer, true>
{
  public:
    Renderer(GraphicsAPI API);

    ~Renderer();

    // 仅限渲染线程：场景和 UI 各自建图、录制，最后统一提交。
    // 所有可能同步上传资源的操作仍必须先于交换链图像获取完成。
    void BeginFrame();
    void ExecuteGraph(RenderGraph &graph);
    RHISubmitResult EndFrame();

    Ref<Mesh> GetOrCreateMesh(AssetHandle meshAssetHandle);

    Ref<Material> GetOrCreateMaterial(AssetHandle materialAssetHandle, const MaterialDesc &desc);

    // 主线程调用的生命周期和更新接口；命令与渲染任务按入队顺序执行。
    RenderSceneHandle RegisterScene();
    void EnqueueSceneUpdate(RenderSceneHandle scene, RenderSceneUpdate update);
    void UnregisterScene(RenderSceneHandle scene);
    void ReleaseCamera(const Camera &camera);
    // 仅用于项目切换；等待旧提交完成后清理以 AssetHandle 为键的项目资源缓存。
    void ClearAssetCache();
    // 管线内部录制场景图，返回可以跨图使用的纹理；不提交，也不等待 GPU。
    SceneRenderOutputs RenderScene(RenderSceneHandle scene, const Camera &camera,
                                   const SceneRenderOptions &options = {});

  private:
    void OnSubmitted(RHISubmissionId submission);

    std::thread::id renderThread;
    std::unordered_map<RenderSceneHandle, Zafkiel::RenderScene> scenes;
    Scope<RenderPipeline> pipeline;
    Scope<RenderGraphResourcePool> renderGraphResourcePool;
    bool frameActive = false;

    std::unordered_map<AssetHandle, Ref<Mesh>> meshes;

    std::unordered_map<AssetHandle, Ref<Material>> materials;

};

}
