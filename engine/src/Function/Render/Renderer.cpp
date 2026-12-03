#include "Function/Render/Renderer.h"
#include "Function/Render/DeferredRenderPipeline.h"
#include "Function/RHI/RHI.h"
#include "Function/RHI/Backends/OpenGL/OpenGLRHI.h"
#include "Function/RHI/Backends/Vulkan/VulkanRHI.h"
#include "Core/Async/TaskGraph.h"

#include "Resource/MaterialAsset.h"
#include "Resource/MeshAsset.h"

namespace Zafkiel 
{
Renderer::Renderer(GraphicsAPI API)
{
    Maths::SetAPI(API);
    TaskGraph::Instance().StartRenderThread();

    Fence initFence;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, API, &initFence](){
        renderThread = std::this_thread::get_id();
        if (API == GraphicsAPI::OpenGL)
        {
            GlobalRHI = CreateScope<OpenGLRHI>();
        }
        else if (API == GraphicsAPI::Vulkan)
        {
            GlobalRHI = CreateScope<VulkanRHI>();
        }
        GlobalRHICmdList = CreateScope<RHICommandListImmediate>(GlobalRHI->GetGraphicsContext(), *GlobalRHI.get());

        renderGraphResourcePool = CreateScope<RenderGraphResourcePool>();
        pipeline = CreateScope<DeferredRenderPipeline>(*renderGraphResourcePool);

        initFence.Signal();
    });

    initFence.Wait();
}

Renderer::~Renderer() 
{
    Fence destroyFence;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [&](){
        GlobalRHI->WaitIdle();
        pipeline = nullptr;
        scenes.clear();
        renderGraphResourcePool = nullptr;
        meshes.clear();
        materials.clear();

        GlobalRHICmdList = nullptr;
        GlobalRHI = nullptr;
        
        destroyFence.Signal();
    });
    destroyFence.Wait();

    TaskGraph::Instance().StopRenderThread();

}

void Renderer::BeginFrame()
{
    if (std::this_thread::get_id() != renderThread)
        Log::Fatal("Renderer::BeginFrame must run on the render thread");
    if (frameActive)
        Log::Fatal("Renderer::BeginFrame requires the previous frame to end first");
    frameActive = true;
}

void Renderer::ExecuteGraph(RenderGraph &graph)
{
    if (std::this_thread::get_id() != renderThread || !frameActive)
        Log::Fatal("Renderer::ExecuteGraph requires an active render-thread frame");
    graph.Execute(*GlobalRHICmdList, renderGraphResourcePool.get());
}

RHISubmitResult Renderer::EndFrame()
{
    if (std::this_thread::get_id() != renderThread)
        Log::Fatal("Renderer::EndFrame must run on the render thread");
    if (!frameActive)
        Log::Fatal("Renderer::EndFrame requires an active frame");
    GlobalRHICmdList->FinalizeContext();
    const auto result = GlobalRHICmdList->Submit();
    OnSubmitted(result.submission);
    frameActive = false;
    return result;
}

RenderSceneHandle Renderer::RegisterScene()
{
    static std::atomic<uint64> next{1};
    const auto id = next.fetch_add(1);
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, id] { scenes.try_emplace(id); });
    return id;
}

void Renderer::EnqueueSceneUpdate(RenderSceneHandle id, RenderSceneUpdate update)
{
    if (update.IsEmpty()) return;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, id, update = MoveTemp(update)] {
        auto it = scenes.find(id);
        if (it == scenes.end()) Log::Fatal("Cannot update an unregistered RenderScene");
        it->second.Apply(update);
    });
}

void Renderer::UnregisterScene(RenderSceneHandle id)
{
    if (!id) return;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, id] {
        pipeline->ReleaseScene(id);
        scenes.erase(id);
    });
}

void Renderer::ReleaseCamera(const Camera &camera)
{
    const auto id = camera.GetID();
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, id] { pipeline->ReleaseCamera(id); });
}

void Renderer::ClearAssetCache()
{
    Fence complete;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, &complete] {
        GlobalRHI->WaitIdle();
        meshes.clear();
        materials.clear();
        complete.Signal();
    });
    complete.Wait();
}

SceneRenderOutputs Renderer::RenderScene(RenderSceneHandle scene, const Camera &camera,
                                         const SceneRenderOptions &options)
{
    if (std::this_thread::get_id() != renderThread || !frameActive)
        Log::Fatal("Renderer::RenderScene requires an active render-thread frame");
    auto it = scenes.find(scene);
    if (it == scenes.end()) Log::Fatal("Cannot render an unregistered RenderScene");
    return pipeline->Render(scene, it->second, camera, options);
}

void Renderer::OnSubmitted(RHISubmissionId submission)
{
    pipeline->OnSubmitted(submission);
    renderGraphResourcePool->OnSubmitted(submission, GlobalRHI->GetCompletedSubmission());
}

Ref<Mesh> Renderer::GetOrCreateMesh(AssetHandle meshAssetHandle)
{
    if (meshes.contains(meshAssetHandle))
    {
        return meshes[meshAssetHandle];
    }

    Ref<Mesh> mesh = CreateRef<Mesh>(meshAssetHandle);

    meshes[meshAssetHandle] = mesh;

    return mesh;
}

Ref<Material> Renderer::GetOrCreateMaterial(AssetHandle materialAssetHandle, const MaterialDesc &desc)
{
    if (materials.contains(materialAssetHandle))
    {
        return materials[materialAssetHandle];
    }

    Ref<Material> material = CreateRef<Material>(materialAssetHandle, desc);

    materials[materialAssetHandle] = material;

    return material;
}

}
