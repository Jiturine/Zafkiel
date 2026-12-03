#include "editor/UILayer.h"
#include "Core/Application/Application.h"
#include "Core/Async/TaskGraph.h"
#include "EditorReflGenerate.h"
#include "EngineReflGenerate.h"
#include "Function/Render/Renderer.h"
#include "Function/Render/Passes/UIPass.h"
#include "Function/Script/ScriptGlue.h"
#include "Function/UI/UISystem.h"
#include "Function/UI/StyledText.h"
#include "Platform/Input/Input.h"
#include "editor/Function/UI/EditorRoot.h"
#include "editor/Function/UI/EditorTheme.h"
#include "editor/Function/UI/EditorDialogs.h"
#include "editor/Function/UI/AssetBrowserPanel.h"
#include "editor/Function/UI/SceneHierarchyPanel.h"
#include "editor/Function/UI/SceneViewPanel.h"
#include "editor/Function/UI/GameViewPanel.h"
#include "editor/Function/UI/InspectorPanel.h"
#include "editor/Function/Scene/EditorSceneManager.h"
#include <SDL3/SDL_dialog.h>

namespace Zafkiel
{
enum class EditorDialogAction { OpenProject, ImportModel, ExportProject };
// 对话框可能在工作线程回调；不持有 UILayer 指针，也不访问任务系统或控件。
struct ProjectDialogState
{
    std::mutex mutex;
    bool alive = true, finished = false;
    std::optional<Path> result;
    std::string error, location;
    EditorDialogAction action = EditorDialogAction::OpenProject;
    Path destination;
    ShaderFamily family = ShaderFamily::PBR;
    uint64 projectRevision = 0;
};

namespace
{
void SDLCALL ProjectSelected(void *data, const char *const *files, int)
{
    std::unique_ptr<std::shared_ptr<ProjectDialogState>> owner(static_cast<std::shared_ptr<ProjectDialogState> *>(data));
    auto state = *owner;
    std::scoped_lock lock(state->mutex);
    if (!state->alive) return;
    if (!files) state->error = SDL_GetError();
    else if (*files) state->result = Path(*files);
    state->finished = true;
}
}

UILayer::UILayer(GraphicsAPI api, Path projectPath)
    : Layer("Editor Layer"), graphicsAPI(api), startupProjectPath(MoveTemp(projectPath)) {}
UILayer::~UILayer() = default;
Ref<EditorRoot> UILayer::GetEditorRoot() const { return editorRoot; }

void UILayer::OnAttach()
{
    Reflection::RegisterEditor();
    Reflection::RegisterEngine();
    ScriptGlue::RegisterComponents();
    FileSystem::SetEngineAssetDirectory(Path(SDL_GetBasePath()) / "assets");
    TaskGraph::Init();
    if (!SDL_Init(SDL_INIT_VIDEO)) Log::Fatal("Could not initialize SDL video: {}", SDL_GetError());
    PlatformApplication::Init();
    auto native = CreateRef<PlatformWindow>(PlatformWindowSpecification{graphicsAPI, "Zafkiel Editor", 1920, 1080});
    PlatformApplication::Instance().AddPlatformWindow(native);
    Renderer::Init(graphicsAPI);
    Fence initialized;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, native, &initialized] {
        viewport = GlobalRHI->CreateViewport(native.get());
        uiPass = CreateScope<UIPass>(viewport->GetFormat());
        UISystem::Init();
        initialized.Signal();
    });
    initialized.Wait();
    auto window = CreateWidget<Window>(native.get());
    window->SetViewport(viewport.get());
    window->SetTheme(EditorTheme::Create(UISystem::Instance().GetDefaultFont()));
    windows.push_back(window);
    UISystem::Instance().AddWindow(window);
    PlatformApplication::Instance().SetEventHandler(&UISystem::Instance());
    session = CreateScope<EditorProjectSession>(Path(SDL_GetBasePath()) / "ScriptCore.dll");
    BuildEditorUI();
    session->confirmUnsaved = [this] { return ConfirmUnsaved(); };
    session->beforeSceneChange = [this] { BeforeSceneChange(); };
    session->beforeProjectClose = [this] {
        editorRoot->CloseAllPanels();
        Renderer::Instance().ClearAssetCache();
    };
    session->changed = [this](bool projectChanged) { SessionChanged(projectChanged); };
    if (!startupProjectPath.empty()) session->OpenProject(startupProjectPath);
}

void UILayer::BuildEditorUI()
{
    editorRoot = CreateWidget<EditorRoot>(EditorRootArgs{
        .openProject = [this] { ShowOpenProject(); },
        .closeProject = [this] { session->CloseProject(); },
        .saveScene = [this] { session->SaveScene(); },
        .exportProject = [this] { ShowDialog(EditorDialogAction::ExportProject); },
        .exit = [this] { RequestExit(); },
        .canSave = [this] { return session->HasScene() && !session->IsRunning(); },
        .canExport = [this] { return session->HasProject() && !session->IsRunning() && !projectDialog; },
        .createPanel = [this](auto type, auto id) { return CreatePanel(type, id); },
        .panelClosing = [this](auto type, const auto &panel) { ClosePanelResources(type, panel); },
        .lastGameViewClosed = [this] { session->StopRuntime(); },
    });
    windows.front()->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[editorRoot]);
}

Ref<Widget> UILayer::CreatePanel(EditorPanelType type, EditorPanelID id)
{
    auto dispatch = [this, id](std::function<void()> action) {
        editorRoot->Queue([this, id, action = MoveTemp(action)] { if (editorRoot->GetPanel(id)) action(); });
    };
    switch (type)
    {
    case EditorPanelType::Assets:
        return CreateWidget<AssetBrowserPanel>(session->GetProject()->GetAssetDirectory(),
            [this](AssetHandle handle) { session->OpenScene(handle); }, dispatch,
            [this](Path folder, ShaderFamily family) { ShowDialog(EditorDialogAction::ImportModel, MoveTemp(folder), family); },
            [this](AssetHandle handle) { session->SetStartScene(handle); },
            [this](Path folder) {
                if (!session->CreateScene(folder)) return;
                for (const auto &entry : editorRoot->GetPanels())
                    if (entry.type == EditorPanelType::Assets) entry.widget.As<AssetBrowserPanel>()->Refresh();
            });
    case EditorPanelType::SceneHierarchy:
    {
        auto panel = CreateWidget<SceneHierarchyPanel>(session->GetWorld());
        panel->SetModelDropEnabled(!session->IsRunning());
        panel->SetOnFocusEntity([this, dispatch](UUID entity) {
            const auto scene = renderScene;
            dispatch([this, scene, entity] {
                if (scene != renderScene || !session->GetWorld()) return;
                for (const auto &entry : editorRoot->GetPanels())
                    if (entry.type == EditorPanelType::SceneView)
                        entry.widget.As<SceneViewPanel>()->FrameEntity(*session->GetWorld(), entity);
            });
        });
        panel->SetOnDeleteEntity([this, dispatch](UUID entity) {
            const auto scene = renderScene;
            dispatch([this, scene, entity] {
                if (scene != renderScene || !session->DeleteEntity(entity)) return;
                SelectEntity(UUID{0});
                for (const auto &entry : editorRoot->GetPanels())
                    if (entry.type == EditorPanelType::SceneHierarchy) entry.widget.As<SceneHierarchyPanel>()->Refresh();
            });
        });
        panel->SetOnSelectionChanged([this](const std::vector<Entity> &selection) {
            if (!updatingSelection) SelectEntity(selection.empty() ? UUID{0} : selection.front().GetUUID());
        });
        panel->SetOnModelDropped([this, dispatch](AssetHandle model, UUID parent) {
            const auto scene = renderScene;
            dispatch([this, scene, model, parent] {
                // 场景或运行模式已切换时，不把旧拖放应用到新 World。
                if (scene != renderScene) return;
                const UUID entity = session->InstantiateModel(model, parent);
                if (entity == UUID{0}) return;
                for (const auto &entry : editorRoot->GetPanels())
                    if (entry.type == EditorPanelType::SceneHierarchy) entry.widget.As<SceneHierarchyPanel>()->Refresh();
                SelectEntity(entity);
                for (const auto &entry : editorRoot->GetPanels())
                    if (entry.type == EditorPanelType::SceneView)
                        entry.widget.As<SceneViewPanel>()->FrameEntity(*session->GetWorld(), entity);
            });
        });
        if (auto *world = session->GetWorld(); world && world->HasEntity(selectedEntity)) panel->SelectEntity(world->GetEntityByUUID(selectedEntity));
        return panel;
    }
    case EditorPanelType::SceneView:
    {
        auto panel = CreateWidget<SceneViewPanel>([this, id](vec2 uv) {
            auto widget = editorRoot->GetPanel(id);
            if (!widget || !session->HasScene()) return;
            latestPickToken = ++nextPickToken;
            widget.As<SceneViewPanel>()->RequestPick(latestPickToken, uv);
        }, [this](const mat4 &matrix) {
            auto *world = session->GetWorld();
            if (world && world->HasEntity(selectedEntity)) world->GetEntityByUUID(selectedEntity).SetWorldMatrix(matrix);
        }, [this, id](uint64 token, RenderSceneHandle scene, uint32 pickedEntity) {
            // 面板先过滤自己的旧请求；这里再检查共享选择与活动场景。
            if (!editorRoot->GetPanel(id) || scene != renderScene || token != latestPickToken) return;
            auto *world = session->GetWorld();
            const auto entity = static_cast<EntityID>(pickedEntity);
            SelectEntity(world && entity != entt::null && world->HasEntity(entity)
                ? world->GetEntityByID(entity).GetUUID() : UUID{0});
        });
        panel->SetHasScene(session->HasScene());
        if (auto *world = session->GetWorld()) panel->InitializeCamera(*world);
        return panel;
    }
    case EditorPanelType::GameView:
    {
        auto panel = CreateWidget<GameViewPanel>([this, dispatch] {
            dispatch([this] { session->StartRuntime(); });
        }, [this, dispatch] { dispatch([this] { session->StopRuntime(); }); });
        panel->Update(session->GetWorld(), session->IsRunning());
        return panel;
    }
    case EditorPanelType::Inspector:
    {
        auto panel = CreateWidget<InspectorPanel>();
        panel->SetSelection(selectedEntity);
        panel->Update(session->GetWorld());
        return panel;
    }
    }
    return nullptr;
}

void UILayer::ClosePanelResources(EditorPanelType type, const Ref<Widget> &panel)
{
    if (panel.Is<EditorViewportPanel>())
    {
        auto view = panel.As<EditorViewportPanel>();
        if (type == EditorPanelType::SceneView) panel.As<SceneViewPanel>()->InvalidatePicking();
        Renderer::Instance().ReleaseCamera(view->GetCamera());
        TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [view] { view->ReleaseRenderResources(); });
    }
    else if (type == EditorPanelType::SceneHierarchy) panel.As<SceneHierarchyPanel>()->SetWorld(nullptr);
    else if (type == EditorPanelType::Inspector)
    {
        auto inspector = panel.As<InspectorPanel>();
        inspector->SetSelection(UUID{0});
        inspector->Update(nullptr);
    }
}

void UILayer::BeforeSceneChange()
{
    updatingSelection = true;
    for (const auto &entry : editorRoot->GetPanels())
    {
        UISystem::Instance().ClearWidgetInteraction(entry.widget);
        if (entry.type == EditorPanelType::SceneHierarchy) entry.widget.As<SceneHierarchyPanel>()->SetWorld(nullptr);
        if (entry.type == EditorPanelType::Inspector)
        {
            auto inspector = entry.widget.As<InspectorPanel>();
            inspector->SetSelection(UUID{0});
            inspector->Update(nullptr);
        }
        if (entry.type == EditorPanelType::SceneView)
        {
            auto view = entry.widget.As<SceneViewPanel>();
            view->SetHasScene(false);
        }
        if (entry.widget.Is<EditorViewportPanel>())
        {
            auto view = entry.widget.As<EditorViewportPanel>();
            TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [view] { view->ReleaseRenderResources(); });
        }
    }
    updatingSelection = false;
    selectedEntity = UUID{0};
    latestPickToken = ++nextPickToken;
    Renderer::Instance().UnregisterScene(renderScene);
    renderScene = 0;
    sceneSync.Reset();
}

void UILayer::SessionChanged(bool projectChanged)
{
    if (projectChanged) ++projectRevision;
    Renderer::Instance().UnregisterScene(renderScene);
    renderScene = 0;
    sceneSync.Reset();
    editorRoot->SetProjectOpen(session->HasProject());
    auto *world = session->GetWorld();
    if (world) renderScene = Renderer::Instance().RegisterScene();
    const auto handle = session->HasScene() ? EditorSceneManager::Instance().GetEditorSceneHandle() : AssetHandle{0};
    updatingSelection = true;
    for (const auto &entry : editorRoot->GetPanels())
    {
        if (entry.type == EditorPanelType::SceneHierarchy)
        {
            auto panel = entry.widget.As<SceneHierarchyPanel>();
            panel->SetWorld(world);
            panel->SetModelDropEnabled(!session->IsRunning());
        }
        if (entry.type == EditorPanelType::SceneView)
        {
            auto view = entry.widget.As<SceneViewPanel>();
            view->SetHasScene(world != nullptr);
            if (world && handle != lastScene) view->InitializeCamera(*world);
        }
        if (entry.type == EditorPanelType::GameView) entry.widget.As<GameViewPanel>()->Update(world, session->IsRunning());
    }
    updatingSelection = false;
    lastScene = handle;
}

void UILayer::SelectEntity(UUID entity)
{
    selectedEntity = entity;
    latestPickToken = ++nextPickToken;
    updatingSelection = true;
    auto *world = session->GetWorld();
    for (const auto &entry : editorRoot->GetPanels())
    {
        if (entry.type == EditorPanelType::SceneHierarchy)
        {
            auto panel = entry.widget.As<SceneHierarchyPanel>();
            if (world && world->HasEntity(entity)) panel->SelectEntity(world->GetEntityByUUID(entity));
            else panel->ClearSelection();
        }
        if (entry.type == EditorPanelType::Inspector)
        {
            auto inspector = entry.widget.As<InspectorPanel>();
            inspector->SetSelection(entity);
            inspector->Update(world);
        }
    }
    updatingSelection = false;
}

void UILayer::ShowOpenProject()
{
    ShowDialog(EditorDialogAction::OpenProject);
}

void UILayer::ShowDialog(EditorDialogAction action, Path destination, ShaderFamily family)
{
    if (projectDialog) return;
    if (action != EditorDialogAction::OpenProject && (!session->HasProject() || session->IsRunning())) return;
    projectDialog = std::make_shared<ProjectDialogState>();
    projectDialog->action = action;
    projectDialog->destination = MoveTemp(destination);
    projectDialog->family = family;
    projectDialog->projectRevision = projectRevision;
    projectDialog->location = session->HasProject() ? session->GetProject()->GetRootDirectory().string() : SDL_GetBasePath();
    static const SDL_DialogFileFilter filters[] = {{"Zafkiel 项目配置", "yaml;yml"}};
    static const SDL_DialogFileFilter models[] = {{"模型文件", "gltf;glb;fbx;obj;dae;blend;3ds;ply;stl"}, {"所有文件", "*"}};
    auto *callback = new std::shared_ptr<ProjectDialogState>(projectDialog);
    auto *window = windows.front()->GetNativeWindow()->GetHandle();
    if (action == EditorDialogAction::ExportProject)
        SDL_ShowOpenFolderDialog(ProjectSelected, callback, window, projectDialog->location.c_str(), false);
    else
        SDL_ShowOpenFileDialog(ProjectSelected, callback, window,
            action == EditorDialogAction::OpenProject ? filters : models,
            action == EditorDialogAction::OpenProject ? 1 : 2, projectDialog->location.c_str(), false);
}

UnsavedDecision UILayer::ConfirmUnsaved()
{
    return ShowUnsavedSceneDialog(windows.front()->GetNativeWindow()->GetHandle());
}

void UILayer::RequestExit()
{
    if (!session->CloseProject()) { PlatformApplication::Instance().CancelQuit(); return; }
    exitRequested = true;
    Application::Instance().Exit();
}

void UILayer::OnUpdate(float timestep)
{
    Input::ClearState();
    PlatformApplication::Instance().PollEvents();
    TaskGraph::Instance().ProcessGameThreadTasks();
    editorRoot->ProcessCommands();
    if (projectDialog)
    {
        std::optional<Path> result;
        bool finished;
        {
            std::scoped_lock lock(projectDialog->mutex);
            finished = projectDialog->finished;
            if (finished) { result = projectDialog->result; if (!projectDialog->error.empty()) Log::Error("{}", projectDialog->error); }
        }
        if (finished)
        {
            auto request = std::exchange(projectDialog, {});
            if (result)
            {
                if (request->action == EditorDialogAction::OpenProject) session->OpenProject(*result);
                // 文件对话框打开期间允许关闭或切换项目，旧请求绝不能写入新项目。
                else if (request->projectRevision == projectRevision && session->HasProject())
                {
                    if (request->action == EditorDialogAction::ImportModel)
                    {
                        session->ImportModel(*result, request->destination, request->family);
                        for (const auto &entry : editorRoot->GetPanels())
                            if (entry.type == EditorPanelType::Assets) entry.widget.As<AssetBrowserPanel>()->Refresh();
                    }
                    else session->Export(*result, Path(SDL_GetBasePath()) / "runtime_template", graphicsAPI);
                }
            }
        }
    }
    if (PlatformApplication::Instance().ShouldQuit()) RequestExit();
    if (exitRequested) return;
    UISystem::Instance().QueryCursor();
    if (Input::IsKeyPressed(KeyCode::S) && (Input::IsKeyDown(KeyCode::LCtrl) || Input::IsKeyDown(KeyCode::RCtrl)))
        if (session->SaveScene())
            for (const auto &entry : editorRoot->GetPanels())
                if (entry.type == EditorPanelType::Assets) entry.widget.As<AssetBrowserPanel>()->Refresh();
    bool gameInput = false;
    for (const auto &entry : editorRoot->GetPanels())
        if (entry.type == EditorPanelType::GameView && entry.widget.As<GameViewPanel>()->GetViewport()->HasKeyboardFocus()) gameInput = true;
    session->Update(timestep, gameInput);
    auto *world = session->GetWorld();
    std::optional<mat4> matrix;
    if (world && world->HasEntity(selectedEntity)) matrix = world->GetEntityByUUID(selectedEntity).GetWorldMatrix();
    for (const auto &entry : editorRoot->GetPanels())
    {
        if (entry.type == EditorPanelType::SceneView) entry.widget.As<SceneViewPanel>()->Update(timestep, matrix);
        if (entry.type == EditorPanelType::GameView) entry.widget.As<GameViewPanel>()->Update(world, session->IsRunning());
        if (entry.type == EditorPanelType::Inspector) entry.widget.As<InspectorPanel>()->Update(world);
    }
    editorRoot->SetStatus(session->GetStatus().empty() ? "尚未打开项目：文件 → 打开项目" : session->GetStatus());
    if (world) Renderer::Instance().EnqueueSceneUpdate(renderScene, sceneSync.Capture(*world));
    if (SDL_GetWindowFlags(windows.front()->GetNativeWindow()->GetHandle()) & SDL_WINDOW_MINIMIZED) { SDL_Delay(10); return; }
    RenderFrame();
}

void UILayer::RenderFrame()
{
    std::vector<Ref<EditorViewportPanel>> views;
    for (const auto &entry : editorRoot->GetPanels())
        if (entry.widget.Is<EditorViewportPanel>())
        {
            auto view = entry.widget.As<EditorViewportPanel>();
            view->CaptureFrame();
            views.push_back(view);
        }
    const auto scene = renderScene;
    Fence complete;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread,
        [this, scene, &views, &complete] {
        std::vector<UIPass::PreparedDrawLists> prepared;
        for (const auto &window : windows) prepared.push_back(uiPass->PrepareWindow(window));
        auto &renderer = Renderer::Instance();
        renderer.BeginFrame();
        RenderGraph uiGraph;
        std::vector<RenderGraphTextureHandle> colors;
        for (const auto &view : views)
        {
            bool visible = false;
            for (const auto &window : windows) visible |= window->WasWidgetPainted(view->GetViewport());
            if (auto color = view->RenderScene(scene, visible)) colors.push_back(uiGraph.ImportTexture("EditorView", color,
                RHITextureState::ShaderReadGraphics(), RHITextureState::ShaderReadGraphics()));
        }
        for (size_t i = 0; i < windows.size(); ++i)
        {
            const auto window = windows[i];
            const auto lists = std::make_shared<UIPass::PreparedDrawLists>(MoveTemp(prepared[i]));
            auto *windowViewport = window->GetViewport();
            auto *buffer = windowViewport->GetBackendTexture();
            const auto target = uiGraph.ImportTexture("UIBackBuffer", Ref<RHITexture>(buffer),
                buffer->GetDesc().initialState, RHITextureState::Present());
            uiGraph.AddPass("UI", [target, colors](RenderGraph &rg) {
                for (auto color : colors) rg.Read(color, RenderGraphTextureUsage::ShaderResource);
                rg.Write(target, RenderGraphTextureUsage::RenderTarget);
            }, [this, window, lists, target](RenderGraph &rg) { uiPass->RenderPreparedWindow(window, rg.GetTexture(target), *lists); });
            uiGraph.AddPass("Present", [target](RenderGraph &rg) { rg.Read(target, RenderGraphTextureUsage::Present); },
                [windowViewport](RenderGraph &rg) { rg.GetCommandList().Present(windowViewport); });
        }
        renderer.ExecuteGraph(uiGraph);
        const auto result = renderer.EndFrame();
        for (const auto &view : views) view->OnSubmitted(result.submission);
        uiPass->OnSubmitted(result.submission);
        complete.Signal();
    });
    complete.Wait();
    for (const auto &view : views) view->ProcessReadbacks();
}

void UILayer::OnDetach()
{
    if (projectDialog) { std::scoped_lock lock(projectDialog->mutex); projectDialog->alive = false; }
    session->Shutdown();
    session = nullptr;
    editorRoot->CloseAllPanels();
    Fence complete;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, &complete] {
        GlobalRHI->WaitIdle();
        editorRoot = nullptr;
        windows.clear();
        uiPass = nullptr;
        viewport = nullptr;
        complete.Signal();
    });
    complete.Wait();
    UISystem::Destroy();
    Renderer::Destroy();
    PlatformApplication::Destroy();
    SDL_Quit();
    TaskGraph::Destroy();
}
}
