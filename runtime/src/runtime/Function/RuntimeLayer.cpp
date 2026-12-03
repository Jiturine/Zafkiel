#include "runtime/Function/RuntimeLayer.h"
#include "runtime/Resource/RuntimeAssetManager.h"
#include "runtime/Function/Scene/RuntimeSceneManager.h"
#include "runtime/Function/Script/RuntimeScriptSession.h"
#include "Core/Application/Application.h"
#include "Core/Async/TaskGraph.h"
#include "Core/Async/Fence.h"
#include "Function/Render/Renderer.h"
#include "Function/Render/Passes/PresentPass.h"
#include "Function/Script/MonoScriptLanguage.h"
#include "Platform/Input/Input.h"

namespace Zafkiel
{

RuntimeLayer::RuntimeLayer(Ref<Project> project, GraphicsAPI api, Path executableDirectory)
    : Layer("Runtime"), project(MoveTemp(project)), api(api), executableDirectory(MoveTemp(executableDirectory)) {}

RuntimeLayer::~RuntimeLayer() = default;

void RuntimeLayer::OnAttach()
{
    auto fail = [](std::string_view message) {
        Log::Error("Runtime startup failed: {}", message);
        Application::Instance().Exit(1);
    };
    if (!project || static_cast<uint64>(project->GetStartScene()) == 0)
        return fail("project has no startup scene");
    if (api != GraphicsAPI::OpenGL && api != GraphicsAPI::Vulkan)
        return fail("unsupported graphics API");
    if (!RuntimeAssetManager::Init(project->GetAssetDirectory())) return fail("asset registration failed");
    assetsInitialized = true;
    auto &assets = RuntimeAssetManager::Instance();
    if (!assets.IsAssetValid(project->GetStartScene()) ||
        assets.GetAssetMetadata(project->GetStartScene())->type != AssetType::Scene ||
        !assets.LoadAsset(project->GetStartScene()))
        return fail("startup scene or its dependencies are invalid");
    if (!RuntimeSceneManager::Init()) return fail("scene manager initialization failed");
    scenesInitialized = true;
    if (!project->GetScriptAssembly().empty())
    {
        std::error_code error;
        if (!std::filesystem::is_regular_file(project->GetScriptAssembly(), error) || error)
            return fail("game assembly is missing; compile scripts in the Editor first");
        MonoScriptLanguage::Init(false, executableDirectory);
        languageInitialized = true;
    }
    scripts = CreateScope<RuntimeScriptSession>(RuntimeSceneManager::Instance(),
        languageInitialized ? &MonoScriptLanguage::Instance() : nullptr);
    if (!scripts->Initialize(*project, executableDirectory / "ScriptCore.dll"))
        return fail("script initialization failed");

    FileSystem::SetEngineAssetDirectory(executableDirectory / "assets");
    std::error_code error;
    if (!std::filesystem::is_regular_file(executableDirectory / "assets/shaders/PresentVS.glsl", error))
        return fail("engine shaders are missing beside the executable");
    if (!SDL_Init(SDL_INIT_VIDEO)) return fail(SDL_GetError());
    sdlInitialized = true;
    TaskGraph::Init();
    tasksInitialized = true;
    PlatformApplication::Init();
    platformInitialized = true;
    PlatformApplication::Instance().SetEventHandler(this);
    const auto &config = project->GetConfig();
    window = CreateRef<PlatformWindow>(PlatformWindowSpecification{
        .graphicsAPI = api, .title = project->GetName(), .width = config.windowWidth, .height = config.windowHeight});
    PlatformApplication::Instance().AddPlatformWindow(window);
    Renderer::Init(api);
    rendererInitialized = true;
    Fence initialized;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, &initialized] {
        viewport = GlobalRHI->CreateViewport(window.get());
        presentPass = CreateScope<PresentPass>(viewport->GetFormat());
        renderWidth = window->GetWidth();
        renderHeight = window->GetHeight();
        initialized.Signal();
    });
    initialized.Wait();
    if (!scripts->Start(project->GetStartScene())) return fail("startup scene could not be instantiated");
    if (!RuntimeSceneManager::Instance().UpdateMainCamera(camera, config.windowWidth, config.windowHeight))
        return fail("startup scene has no valid main camera");
    renderScene = Renderer::Instance().RegisterScene();
    ready = true;
    Log::Info("Runtime started project '{}'", project->GetName());
}

void RuntimeLayer::OnUpdate(float timestep)
{
    if (!ready) return;
    Input::ClearState();
    PlatformApplication::Instance().PollEvents();
    TaskGraph::Instance().ProcessGameThreadTasks();
    if (PlatformApplication::Instance().ShouldQuit())
    {
        Application::Instance().Exit();
        return;
    }
    scripts->Update(timestep);
    int width = 0, height = 0;
    if (!SDL_GetWindowSizeInPixels(window->GetHandle(), &width, &height))
    {
        Log::Error("Cannot query runtime window dimensions: {}", SDL_GetError());
        Application::Instance().Exit(1);
        return;
    }
    if (SDL_GetWindowFlags(window->GetHandle()) & SDL_WINDOW_MINIMIZED) width = height = 0;
    if (!RuntimeSceneManager::Instance().UpdateMainCamera(camera, std::max(0, width), std::max(0, height)))
    {
        Application::Instance().Exit(1);
        return;
    }
    if (!width || !height)
    {
        SDL_Delay(10);
        return;
    }
    auto update = sceneSync.Capture(RuntimeSceneManager::Instance().GetActiveScene().GetWorld());
    Renderer::Instance().EnqueueSceneUpdate(renderScene, MoveTemp(update));
    const Camera snapshot = camera;
    Fence rendered;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, snapshot, &rendered] {
        auto &renderer = Renderer::Instance();
        renderer.BeginFrame();
        const auto width = snapshot.GetViewportWidth(), height = snapshot.GetViewportHeight();
        if (renderWidth != width || renderHeight != height)
        {
            viewport->Resize(width, height);
            renderWidth = width;
            renderHeight = height;
        }
        // 先完成可能上传资源的场景录制，再获取交换链图像。
        const auto output = renderer.RenderScene(renderScene, snapshot);
        auto *backBuffer = viewport->GetBackendTexture();
        RenderGraph graph;
        const auto source = graph.ImportTexture("SceneColor", output.color,
            RHITextureState::ShaderReadGraphics(), RHITextureState::ShaderReadGraphics());
        const auto target = graph.ImportTexture("BackBuffer", Ref<RHITexture>(backBuffer),
            backBuffer->GetDesc().initialState, RHITextureState::Present());
        graph.AddPass("FullscreenDisplay",
            [=](auto &rg) {
                rg.Read(source, RenderGraphTextureUsage::ShaderResource);
                rg.Write(target, RenderGraphTextureUsage::RenderTarget);
            },
            [=, this](auto &rg) { presentPass->Render(rg.GetTexture(source), rg.GetTexture(target)); });
        graph.AddPass("Present", [=](auto &rg) { rg.Read(target, RenderGraphTextureUsage::Present); },
            [=, this](auto &rg) { (void)rg.GetTexture(target); rg.GetCommandList().Present(viewport.get()); });
        renderer.ExecuteGraph(graph);
        renderer.EndFrame();
        rendered.Signal();
    });
    // 先沿用主线程等待渲染录制的模式，不在这一轮改 CPU 帧流水线。
    rendered.Wait();
}

void RuntimeLayer::OnDetach()
{
    ready = false;
    if (rendererInitialized)
    {
        Renderer::Instance().UnregisterScene(renderScene);
        Renderer::Instance().ReleaseCamera(camera);
        Fence released;
        TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, &released] {
            GlobalRHI->WaitIdle();
            presentPass = nullptr;
            viewport = nullptr;
            released.Signal();
        });
        released.Wait();
    }
    scripts = nullptr;
    if (scenesInitialized) RuntimeSceneManager::Destroy();
    if (languageInitialized) MonoScriptLanguage::Destroy();
    if (rendererInitialized) Renderer::Destroy();
    if (assetsInitialized) RuntimeAssetManager::Destroy();
    if (platformInitialized)
    {
        PlatformApplication::Instance().SetEventHandler(nullptr);
        PlatformApplication::Destroy();
    }
    window = nullptr;
    if (tasksInitialized) TaskGraph::Destroy();
    if (sdlInitialized) SDL_Quit();
    scenesInitialized = languageInitialized = assetsInitialized = false;
    rendererInitialized = platformInitialized = tasksInitialized = sdlInitialized = false;
}

}
