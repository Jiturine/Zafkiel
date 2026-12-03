#ifdef ZAFKIEL_EDITOR_HOST
#include "editor/UILayer.h"
#include "editor/Function/UI/Docking/DockTabStack.h"
#include "editor/Function/UI/EditorRoot.h"
#include "editor/Function/UI/SceneViewPanel.h"
#include "editor/Function/UI/GameViewPanel.h"
#include "editor/Function/UI/SceneHierarchyPanel.h"
#include "editor/Function/UI/InspectorPanel.h"
#include "editor/Function/UI/AssetBrowserPanel.h"
#include "editor/Resource/EditorAssetManager.h"
#include "Core/Async/TaskGraph.h"
#include "Core/Async/Fence.h"
#include "Function/Render/Renderer.h"
#include "Function/RenderGraph/RenderGraphUtils.h"
#include <stb_image_write.h>
#include "Function/UI/MenuItem.h"
#include "Function/UI/StyledButton.h"
#include "Function/UI/PopupLayer.h"
#else
#include "runtime/Function/RuntimeLayer.h"
#endif
#include "Function/Scene/SceneManager.h"
#include "Core/Application/Application.h"
#include "Core/Project/Project.h"
#include "Core/Meta/Serializer/BinarySerializer.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"
#include "Resource/MaterialAsset.h"
#include "Resource/MeshAsset.h"
#include "Function/UI/UISystem.h"
#include "EngineReflGenerate.h"

using namespace Zafkiel;

namespace
{
#ifdef ZAFKIEL_EDITOR_HOST
bool ContainsMenuLabel(const Ref<Widget> &widget, std::string_view label)
{
    if (widget.Is<StyledText>() && widget.As<StyledText>()->GetText() == label) return true;
    std::vector<ArrangedWidget> children;
    widget->ArrangeChildren(widget->GetPaintGeometry(), children);
    return std::ranges::any_of(children, [&](const auto &child) { return ContainsMenuLabel(child.widget, label); });
}

Ref<Widget> FindMenuItem(const Ref<Widget> &widget, std::string_view label)
{
    if ((widget.Is<MenuItem>() || widget.Is<StyledButton>()) && ContainsMenuLabel(widget, label)) return widget;
    std::vector<ArrangedWidget> children;
    widget->ArrangeChildren(widget->GetPaintGeometry(), children);
    for (const auto &child : children)
        if (auto item = FindMenuItem(child.widget, label)) return item;
    return nullptr;
}

bool ValidateEditorWorkflows(UILayer &layer, SDL_Window *nativeWindow)
{
    auto &ui = UISystem::Instance();
    auto root = layer.GetEditorRoot();
    auto &session = layer.GetProjectSession();
    if (root->GetPanels().size() != 5 || !session.HasProject() || session.HasScene() ||
        !root->GetDockSpace()->GetSubWindows().empty()) return false;
    const auto &defaults = root->GetPanels();
    if (defaults[0].type != EditorPanelType::SceneView || defaults[1].type != EditorPanelType::GameView ||
        defaults[2].type != EditorPanelType::SceneHierarchy || defaults[3].type != EditorPanelType::Assets ||
        defaults[4].type != EditorPanelType::Inspector) return false;
    auto area = [&](size_t i) { return defaults[i].tab->GetParent()->GetParentStack()->GetPaintGeometry(); };
    auto sceneArea = area(0), gameArea = area(1), hierarchyArea = area(2), assetArea = area(3), inspectorArea = area(4);
    if (sceneArea.size.x <= 0 || gameArea.size.y <= 0 || sceneArea.Center().y >= gameArea.Center().y ||
        gameArea.Center().x >= hierarchyArea.Center().x || hierarchyArea.Center().x >= assetArea.Center().x ||
        assetArea.Center().x >= inspectorArea.Center().x) return false;
    const auto defaultSceneID = defaults[0].id;
    if (!session.OpenScene(AssetHandle{1})) return false;
    for (int frame = 0; frame < 3; ++frame) layer.OnUpdate(1.0f / 60.0f);
    if (root->GetPanels().size() != 5 || root->GetPanels()[0].id != defaultSceneID ||
        !root->GetPanel(defaultSceneID).As<SceneViewPanel>()->GetViewport()->GetTexture() ||
        root->GetPanels()[1].widget.As<GameViewPanel>()->HasPicture()) return false;
    // 默认停靠布局已验证，随后单独覆盖菜单新增的浮动、多实例面板行为。
    root->CloseAllPanels();
    auto *editorWorld = session.GetWorld();
    const auto a = root->OpenPanel(EditorPanelType::SceneView);
    const auto b = root->OpenPanel(EditorPanelType::SceneView);
    const auto hierarchyID = root->OpenPanel(EditorPanelType::SceneHierarchy);
    const auto gameA = root->OpenPanel(EditorPanelType::GameView);
    const auto gameB = root->OpenPanel(EditorPanelType::GameView);
    const auto inspectorID = root->OpenPanel(EditorPanelType::Inspector);
    auto first = root->GetPanel(a).As<SceneViewPanel>();
    auto second = root->GetPanel(b).As<SceneViewPanel>();
    auto hierarchy = root->GetPanel(hierarchyID).As<SceneHierarchyPanel>();
    auto game1 = root->GetPanel(gameA).As<GameViewPanel>();
    auto game2 = root->GetPanel(gameB).As<GameViewPanel>();
    auto inspector = root->GetPanel(inspectorID).As<InspectorPanel>();
    auto tabFor = [&](EditorPanelID id) {
        return std::ranges::find(root->GetPanels(), id, &EditorPanelInstance::id)->tab;
    };
    // 固定测试布局，避免浮动面板重叠遮住鼠标测试目标。
    auto place = [&](EditorPanelID id, vec2 position, vec2 size) {
        tabFor(id)->GetParent()->GetParentStack()->GetDockSpace()->GetParentSubWindow()->Construct(position, size);
    };
    SDL_SetWindowSize(nativeWindow, 1280, 900);
    place(a, vec2(10, 55), vec2(550, 340));
    place(b, vec2(580, 55), vec2(470, 300));
    place(hierarchyID, vec2(10, 430), vec2(280, 300));
    place(gameA, vec2(310, 430), vec2(420, 300));
    place(gameB, vec2(750, 430), vec2(390, 280));
    place(inspectorID, vec2(1060, 55), vec2(210, 340));
    second->GetCamera().SetPosition(vec3(1, 0, 4));
    SDL_Event enter{};
    enter.type = SDL_EVENT_WINDOW_MOUSE_ENTER;
    enter.window.windowID = SDL_GetWindowID(nativeWindow);
    SDL_PushEvent(&enter);
    layer.OnUpdate(1.0f / 60.0f);
    auto window = ui.FindWindowByPlatformWindow(PlatformApplication::Instance().GetCurrentUnderCursorWindow());
    if (!window) return false;

    for (int frame = 0; frame < 3; ++frame) layer.OnUpdate(1.0f / 60.0f);
    if (!first->GetViewport()->GetTexture() || !second->GetViewport()->GetTexture() ||
        first->GetViewport()->GetTexture() == second->GetViewport()->GetTexture() ||
        first->GetCamera().GetID() == second->GetCamera().GetID() ||
        first->GetViewport()->GetTexture()->GetWidth() == second->GetViewport()->GetTexture()->GetWidth()) return false;

    auto pointerEvent = [&](SDL_EventType type, vec2 position, uint8 button = SDL_BUTTON_LEFT) {
        SDL_Event event{};
        event.type = type;
        if (type == SDL_EVENT_MOUSE_MOTION)
        {
            event.motion.windowID = SDL_GetWindowID(nativeWindow);
            event.motion.x = position.x;
            event.motion.y = position.y;
        }
        else
        {
            event.button.windowID = SDL_GetWindowID(nativeWindow);
            event.button.button = button;
            event.button.clicks = 1;
            event.button.x = position.x;
            event.button.y = position.y;
        }
        SDL_PushEvent(&event);
    };
    auto click = [&](vec2 point) {
        pointerEvent(SDL_EVENT_MOUSE_MOTION, point);
        pointerEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, point);
        pointerEvent(SDL_EVENT_MOUSE_BUTTON_UP, point);
        layer.OnUpdate(1.0f / 60.0f);
    };

    auto unlitButton = FindMenuItem(first, "基础色（无光照）");
    auto litButton = FindMenuItem(first, "光照");
    if (!unlitButton || !litButton) return false;
    click(unlitButton->GetPaintGeometry().Center());
    if (!first->IsUnlitPreview() || second->IsUnlitPreview() || !first->GetViewport()->GetTexture())
    { Log::Error("Scene view preview modes were not independent"); return false; }
    click(litButton->GetPaintGeometry().Center());
    if (first->IsUnlitPreview()) return false;

    // 点击首个场景视口的三角形，异步读回应同步至共享层级选择。
    auto imageArea = first->GetViewport()->GetPaintGeometry();
    click(imageArea.Center() + vec2(0, 20));
    bool picked = false;
    for (int frame = 0; frame < 30 && !picked; ++frame)
    {
        layer.OnUpdate(1.0f / 60.0f);
        picked = !hierarchy->GetTreeView()->GetSelectionModel().GetSelectedItems().empty();
    }
    if (!picked) { Log::Error("Editor viewport pick did not reach hierarchy"); return false; }
    if (inspector->GetSelection() != hierarchy->GetTreeView()->GetSelectionModel().GetSelectedItems().front().GetUUID() ||
        inspector->GetSections().empty()) return false;

    click(game1->GetStartButton()->GetPaintGeometry().Center());
    if (!session.IsRunning() || session.GetWorld() == editorWorld || !game1->HasPicture() || !game2->HasPicture()) return false;
    if (inspector->GetSelection() != UUID{0} || !inspector->GetSections().empty()) return false;
    auto *runtimeWorld = session.GetWorld();
    if (session.StartRuntime() || session.GetWorld() != runtimeWorld) return false;
    for (int frame = 0; frame < 3; ++frame) layer.OnUpdate(1.0f / 60.0f);
    if (!game1->GetViewport()->GetTexture() || !game2->GetViewport()->GetTexture() ||
        game1->GetViewport()->GetTexture() == game2->GetViewport()->GetTexture()) return false;
    // 关闭第一个游戏视口不能停止共享游戏，关闭最后一个必须停止。
    click(tabFor(gameA)->GetCloseButton()->GetPaintGeometry().Center());
    if (root->GetPanel(gameA) || !session.IsRunning()) return false;
    click(tabFor(gameB)->GetCloseButton()->GetPaintGeometry().Center());
    if (root->GetPanel(gameB) || session.IsRunning() || session.GetWorld() != editorWorld) return false;

    // 模型从文件行拖到层级行或空白处，必须经过正式的捕获释放、命中和事件后命令队列。
    const auto assetsID = root->OpenPanel(EditorPanelType::Assets);
    const auto otherHierarchyID = root->OpenPanel(EditorPanelType::SceneHierarchy);
    place(assetsID, vec2(330, 735), vec2(480, 160));
    place(otherHierarchyID, vec2(750, 430), vec2(280, 280));
    auto browser = root->GetPanel(assetsID).As<AssetBrowserPanel>();
    auto otherHierarchy = root->GetPanel(otherHierarchyID).As<SceneHierarchyPanel>();
    layer.OnUpdate(1.0f / 60.0f);
    const auto browserArea = browser->GetPaintGeometry();
    // Use the panel's left padding: the short list may fill all of its own height.
    const auto blankAssets = browserArea.position + vec2(3, browserArea.size.y - 12);
    pointerEvent(SDL_EVENT_MOUSE_MOTION, blankAssets);
    pointerEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, blankAssets, SDL_BUTTON_RIGHT);
    pointerEvent(SDL_EVENT_MOUSE_BUTTON_UP, blankAssets, SDL_BUTTON_RIGHT);
    layer.OnUpdate(1.0f / 60.0f);
    if (window->GetPopupLayer()->GetEntries().empty()) { Log::Error("Asset context menu did not open"); return false; }
    auto newSceneItem = FindMenuItem(window->GetPopupLayer()->GetEntries().back().root, "新建场景");
    if (!newSceneItem) { Log::Error("Asset background menu does not offer scene creation"); return false; }
    auto menuArea = newSceneItem->GetPaintGeometry();
    const auto menuPath = ui.LocateWidgetsInWindow(window, menuArea.Center());
    if (!menuPath.ContainsWidget(newSceneItem))
    {
        Log::Error("New scene menu item was not hit at {},{} (size {},{})", menuArea.position.x,
            menuArea.position.y, menuArea.size.x, menuArea.size.y);
        return false;
    }
    click(menuArea.Center());
    const auto createdScene = EditorAssetManager::Instance().GetRegisteredAsset("NewScene.zaf");
    if (createdScene == AssetHandle{0} || !session.HasScene() || session.HasUnsavedChanges())
    { Log::Error("Asset context menu did not create and open a scene: {}", session.GetStatus()); return false; }
    editorWorld = session.GetWorld();
    if (!browser->Navigate("models")) return false;
    layer.OnUpdate(1.0f / 60.0f);
    auto dragModel = [&](vec2 target, UUID expectedParent) {
        const auto count = editorWorld->AllEntities().size();
        const auto sourcePoint = browser->GetList()->GetRows().front()->GetPaintGeometry().Center();
        pointerEvent(SDL_EVENT_MOUSE_MOTION, sourcePoint);
        pointerEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, sourcePoint);
        layer.OnUpdate(1.0f / 60.0f);
        pointerEvent(SDL_EVENT_MOUSE_MOTION, sourcePoint + vec2(20, 0));
        layer.OnUpdate(1.0f / 60.0f);
        pointerEvent(SDL_EVENT_MOUSE_MOTION, target);
        layer.OnUpdate(1.0f / 60.0f);
        if (editorWorld->AllEntities().size() != count) return false;
        pointerEvent(SDL_EVENT_MOUSE_BUTTON_UP, target);
        layer.OnUpdate(1.0f / 60.0f);
        const auto &selected = hierarchy->GetTreeView()->GetSelectionModel().GetSelectedItems();
        const auto &otherSelected = otherHierarchy->GetTreeView()->GetSelectionModel().GetSelectedItems();
        if (editorWorld->AllEntities().size() <= count || selected.size() != 1 || otherSelected != selected ||
            inspector->GetSelection() != selected.front().GetUUID()) return false;
        const Entity instance = selected.front();
        return expectedParent == UUID{0} ? !instance.HasParent()
            : instance.HasParent() && instance.GetParent().GetUUID() == expectedParent;
    };
    if (browser->GetList()->GetVisibleItems().size() != 1) return false;
    const auto parent = hierarchy->GetTreeView()->GetVisibleItems().front().GetUUID();
    const auto nodePoint = hierarchy->GetTreeView()->GetRows().front()->GetPaintGeometry().Center();
    if (!dragModel(nodePoint, parent)) { Log::Error("Model drop onto hierarchy node failed"); return false; }
    const auto hierarchyGeometry = hierarchy->GetPaintGeometry();
    if (!dragModel(hierarchyGeometry.position + hierarchyGeometry.size - vec2(10), UUID{0}))
    { Log::Error("Model drop onto hierarchy root failed"); return false; }
    const auto deleting = hierarchy->GetTreeView()->GetSelectionModel().GetSelectedItems().front();
    const auto deletedID = deleting.GetUUID();
    const auto beforeDelete = editorWorld->AllEntities().size();
    const auto &visible = hierarchy->GetTreeView()->GetVisibleItems();
    const auto index = std::ranges::find(visible, deleting) - visible.begin();
    if (index == visible.size()) return false;
    auto deleteArea = hierarchy->GetTreeView()->GetRows()[index]->GetPaintGeometry();
    pointerEvent(SDL_EVENT_MOUSE_MOTION, deleteArea.Center());
    pointerEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, deleteArea.Center(), SDL_BUTTON_RIGHT);
    pointerEvent(SDL_EVENT_MOUSE_BUTTON_UP, deleteArea.Center(), SDL_BUTTON_RIGHT);
    layer.OnUpdate(1.0f / 60.0f);
    if (window->GetPopupLayer()->GetEntries().empty()) return false;
    auto deleteItem = FindMenuItem(window->GetPopupLayer()->GetEntries().back().root, "删除节点及子节点");
    if (!deleteItem) return false;
    click(deleteItem->GetPaintGeometry().Center());
    if (editorWorld->HasEntity(deletedID) || editorWorld->AllEntities().size() >= beforeDelete ||
        !hierarchy->GetTreeView()->GetSelectionModel().GetSelectedItems().empty() ||
        !otherHierarchy->GetTreeView()->GetSelectionModel().GetSelectedItems().empty() ||
        inspector->GetSelection() != UUID{0} || !inspector->GetSections().empty())
    { Log::Error("Hierarchy context deletion did not synchronize the scene and selection"); return false; }
    if (!session.HasUnsavedChanges() || !session.SaveScene()) return false;
    root->ClosePanel(assetsID);
    root->ClosePanel(otherHierarchyID);

    auto target = tabFor(a)->GetParent()->GetParentStack();
    auto source = tabFor(b)->GetParent()->GetParentStack();
    auto dragged = tabFor(b);

    // 使用正式鼠标事件经过拖拽检测、浮动预览、命中测试和冒泡处理，不直接调用面板的 OnDrop。
    const auto title = dragged->GetPaintGeometry();
    const vec2 start = title.position + vec2(30, title.size.y * 0.5f);
    pointerEvent(SDL_EVENT_MOUSE_MOTION, start);
    pointerEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, start);
    layer.OnUpdate(1.0f / 60.0f);
    const auto bar = source->GetDockTabBar()->GetPaintGeometry();
    pointerEvent(SDL_EVENT_MOUSE_MOTION, vec2(start.x, bar.position.y + bar.size.y + 15.0f));
    layer.OnUpdate(1.0f / 60.0f);
    const auto targetGeometry = target->GetPaintGeometry();
    const vec2 blankEdge(targetGeometry.position.x + targetGeometry.size.x * 0.5f,
                         targetGeometry.position.y + targetGeometry.size.y - 2.0f);
    pointerEvent(SDL_EVENT_MOUSE_MOTION, blankEdge);
    layer.OnUpdate(1.0f / 60.0f);
    const auto path = ui.LocateWidgetsInWindow(window, blankEdge);
    const bool hitBlankPanel = path.ContainsWidget(target);
    pointerEvent(SDL_EVENT_MOUSE_BUTTON_UP, blankEdge);
    layer.OnUpdate(1.0f / 60.0f);
    if (!hitBlankPanel || !dragged->GetParent()) return false;
    const auto moved = dragged->GetParent()->GetParentStack();
    bool passed = moved && moved != source && moved != target &&
        moved->GetPaintGeometry().Center().y > target->GetPaintGeometry().Center().y;
    if (!passed) return false;
    click(dragged->GetCloseButton()->GetPaintGeometry().Center());
    if (root->GetPanel(b)) return false;
    // 连续关闭、重开、同项目关闭重开，覆盖在途纹理与 Camera 状态回收。
    root->CloseAllPanels();
    for (int i = 0; i < 4; ++i)
    {
        const auto id = root->OpenPanel(EditorPanelType::SceneView);
        layer.OnUpdate(1.0f / 60.0f);
        root->ClosePanel(id);
    }
    const auto projectPath = session.GetProject()->GetConfigPath();
    passed = session.CloseProject() && session.OpenProject(projectPath) && !session.HasScene() &&
        root->GetPanels().size() == 5 && root->GetDockSpace()->GetSubWindows().empty();
    if (passed) Log::Info("Editor workflow validation passed: independent views and preview modes, async picking, shared game, new scene, model drag/drop and subtree deletion, close and docking");
    return passed;
}

bool CaptureModelView(const Ref<SceneViewPanel> &view, const Path &file)
{
    const auto texture = view->GetViewport()->GetTexture();
    if (!texture) return false;
    const uint32 width = texture->GetWidth(), height = texture->GetHeight();
    std::vector<uint8> pixels;
    Fence done;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [&] {
        auto &renderer = Renderer::Instance();
        renderer.BeginFrame();
        RenderGraph graph;
        auto source = graph.ImportTexture("Model.Capture", texture, RHITextureState::ShaderReadGraphics(),
            RHITextureState::ShaderReadGraphics());
        RenderGraphTextureReadback readback("Model.Capture");
        readback.EnqueueCopy(graph, source, {.width = width, .height = height}, width * height * 4);
        renderer.ExecuteGraph(graph);
        const auto submitted = renderer.EndFrame();
        readback.OnSubmitted(submitted.submission);
        GlobalRHI->WaitForSubmission(submitted.submission);
        auto results = readback.PollCompleted();
        if (results.size() == 1)
            pixels.assign(results.front().data.Data<uint8>(), results.front().data.Data<uint8>() + width * height * 4);
        done.Signal();
    });
    done.Wait();
    if (pixels.empty()) return false;
    for (uint32 y = 0; y < height / 2; ++y)
        for (uint32 x = 0; x < width * 4; ++x)
            std::swap(pixels[y * width * 4 + x], pixels[(height - 1 - y) * width * 4 + x]);
    return stbi_write_png(file.string().c_str(), width, height, 4, pixels.data(), width * 4) != 0;
}

bool ValidateImportedModel(UILayer &layer, SDL_Window *window, const Path &source, const Path &capture)
{
    auto &session = layer.GetProjectSession();
    if (!session.CreateScene() || !session.ImportModel(source, "models", ShaderFamily::PBR)) return false;
    const auto path = Path("models") / (source.stem().string() + "_generated") / "model" / (source.stem().string() + ".model");
    const auto id = session.InstantiateModel(EditorAssetManager::Instance().GetRegisteredAsset(path));
    if (id == UUID{0}) return false;
    auto root = layer.GetEditorRoot();
    root->CloseAllPanels();
    SDL_SetWindowSize(window, 1280, 900);
    layer.OnUpdate(1.0f / 60.0f);
    const auto panel = root->OpenPanel(EditorPanelType::SceneView);
    auto view = root->GetPanel(panel).As<SceneViewPanel>();
    for (int frame = 0; frame < 12; ++frame) layer.OnUpdate(1.0f / 60.0f);
    if (!CaptureModelView(view, capture.string() + "-default.png")) return false;
    if (!view->FrameEntity(*session.GetWorld(), id)) return false;
    Log::Info("Imported model {}: {} entities; framed camera {},{},{} near {} far {}", source.string(),
        session.GetWorld()->AllEntities().size(), view->GetCamera().GetPosition().x,
        view->GetCamera().GetPosition().y, view->GetCamera().GetPosition().z,
        view->GetCamera().GetPerspectiveNearClip(), view->GetCamera().GetPerspectiveFarClip());
    for (int frame = 0; frame < 12; ++frame) layer.OnUpdate(1.0f / 60.0f);
    if (!CaptureModelView(view, capture.string() + "-framed.png")) return false;
    view->SetUnlitPreview(true);
    for (int frame = 0; frame < 12; ++frame) layer.OnUpdate(1.0f / 60.0f);
    if (!CaptureModelView(view, capture.string() + "-albedo.png")) return false;
    view->SetUnlitPreview(false);
    // Optional asset diagnostic: this camera is inside the Sponza courtyard,
    // above its floor rather than at the origin used by a blank scene.
    if (source.parent_path().filename() == "sponza_palace")
    {
        view->GetCamera().SetPerspective(60, 0.05f, 100);
        view->GetCamera().SetPosition(vec3(8, 1.6f, 0));
        view->GetCamera().SetLookAtDir(vec3(-1, 0.1f, 0));
        view->GetCamera().MarkCut();
        for (int frame = 0; frame < 12; ++frame) layer.OnUpdate(1.0f / 60.0f);
        if (!CaptureModelView(view, capture.string() + "-interior.png")) return false;
        view->SetUnlitPreview(true);
        for (int frame = 0; frame < 12; ++frame) layer.OnUpdate(1.0f / 60.0f);
        if (!CaptureModelView(view, capture.string() + "-interior-albedo.png")) return false;
    }
    return session.SaveScene(); // Permit the normal quit path without an unsaved-scene dialog.
}
#endif

Ref<Project> CreateFixture(const Path &root)
{
    const auto assets = root / "assets";
    auto saveMetadata = [&](const Path &path, AssetHandle handle, AssetType type, std::vector<AssetHandle> dependencies = {}) {
        const auto metadata = CreateRef<FileAssetMetadata>(handle, type, dependencies, path);
        if (type == AssetType::Material) metadata->detail.As<MaterialMetadata>().name = "GPU fixture";
        FileSystem::SaveText(assets / (path.string() + ".meta"), CreateAssetMetadataSerializer(type)->Serialize(metadata));
    };
    std::vector<MeshVertex> vertices(3);
    vertices[0].position = vec3(-1, -1, 0);
    vertices[1].position = vec3(1, -1, 0);
    vertices[2].position = vec3(0, 1, 0);
    for (auto &vertex : vertices) { vertex.normal = vec3(0, 0, 1); vertex.tangent = vec4(1, 0, 0, 1); }
    const uint32 indices[] = {0, 1, 2};
    BinarySerializer mesh;
    mesh.BeginMap().Key("Vertices");
    mesh.WritePack(vertices.data(), vertices.size() * sizeof(MeshVertex));
    mesh.Key("Indices");
    mesh.WritePack(indices, sizeof(indices));
    mesh.EndMap();
    FileSystem::SaveBytes(assets / "triangle.mesh", mesh.GetOutput());
    saveMetadata("triangle.mesh", AssetHandle{2}, AssetType::Mesh);
    MaterialAsset material(AssetHandle{3}, "GPU fixture", ShaderFamily::PBR);
    FileSystem::SaveText(assets / "triangle.mat", material.Serialize());
    saveMetadata("triangle.mat", AssetHandle{3}, AssetType::Material);
    FileSystem::SaveText(assets / "models/triangle.model",
        "Root:\n  Name: Dragged Model\n  LocalTransform: [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]\n"
        "  Meshes:\n    - MeshHandle: 2\n      MaterialHandle: 3\n  Children: []\n");
    saveMetadata("models/triangle.model", AssetHandle{4}, AssetType::Model, {AssetHandle{2}, AssetHandle{3}});
    Scene scene("{}");
    scene.GetWorld().SpawnEntity(TransformComponent{}, MeshComponent{AssetHandle{2}}, MaterialComponent{AssetHandle{3}});
    CameraComponent camera;
    camera.isMainCamera = true;
    camera.projectionType = CameraProjectionType::Perspective;
    scene.GetWorld().SpawnEntity(TransformComponent{vec3(0, 0, 4)}, CameraComponent(camera));
    scene.GetWorld().SpawnEntity(TransformComponent{}, LightComponent{});
    FileSystem::SaveText(assets / "main.zaf", scene.Serialize());
    saveMetadata("main.zaf", AssetHandle{1}, AssetType::Scene, {AssetHandle{2}, AssetHandle{3}});
    ProjectConfig config;
    config.name = "Runtime GPU integration";
    config.startScene = AssetHandle{1};
    config.windowWidth = 320;
    config.windowHeight = 240;
    const auto project = CreateRef<Project>(config, root / "project.yaml");
    return project->Save() ? Project::Load(project->GetConfigPath()) : nullptr;
}
}

int main(int argc, char **argv)
{
    const bool modelMode = argc == 5 && std::string_view(argv[2]) == "--model";
#ifndef ZAFKIEL_EDITOR_HOST
    if (modelMode) return 1;
#endif
    if (!modelMode && (argc < 2 || argc > 3)) return 1;
    const std::string_view argument = argv[1];
    if (argument != "--opengl" && argument != "--vulkan") return 1;
    Reflection::RegisterEngine();
    const Path root = std::filesystem::temp_directory_path() /
        ("zafkiel-runtime-gpu-" + std::to_string(static_cast<uint64>(UUID{})));
    const auto project = argc == 3 ? Project::Load(Path(argv[2])) : CreateFixture(root);
    if (!project) return 1;
    const auto api = argument == "--vulkan" ? GraphicsAPI::Vulkan : GraphicsAPI::OpenGL;
#ifdef ZAFKIEL_EDITOR_HOST
    auto layer = CreateRef<UILayer>(api);
    constexpr bool expectsUI = true;
#else
    auto layer = CreateRef<RuntimeLayer>(project, api, Path(SDL_GetBasePath()));
    constexpr bool expectsUI = false;
#endif
    auto &application = Application::Instance();
    application.PushLayer(layer);
    bool passed = layer->IsReady() && UISystem::IsInitialized() == expectsUI;
#ifdef ZAFKIEL_EDITOR_HOST
    passed = passed && !layer->GetProjectSession().HasProject() && layer->GetEditorRoot()->GetPanels().empty();
#endif
    SDL_Window *window = nullptr;
    if (passed)
    {
        int count = 0;
        auto **windows = SDL_GetWindows(&count);
        for (int i = 0; i < count; ++i)
            if ((expectsUI ? "Zafkiel Editor" : project->GetName()) == SDL_GetWindowTitle(windows[i])) window = windows[i];
        SDL_free(windows);
        passed = window != nullptr;
    }
    for (int frame = 0; passed && frame < 16; ++frame)
    {
#ifdef ZAFKIEL_EDITOR_HOST
        if (frame == 2 && !layer->GetProjectSession().OpenProject(project->GetConfigPath())) { passed = false; break; }
#endif
        if (frame == 3) SDL_SetWindowSize(window, 400, 300);
        if (frame == 7) SDL_MinimizeWindow(window);
        if (frame == 9) SDL_RestoreWindow(window);
        SDL_Event motion{};
        motion.type = SDL_EVENT_MOUSE_MOTION;
        motion.motion.windowID = SDL_GetWindowID(window);
        motion.motion.x = 10;
        motion.motion.y = 20;
        SDL_PushEvent(&motion);
        layer->OnUpdate(1.0f / 60.0f);
        passed = application.GetExitCode() == 0 && UISystem::IsInitialized() == expectsUI;
    }
#ifdef ZAFKIEL_EDITOR_HOST
    if (passed && modelMode) passed = ValidateImportedModel(*layer, window, Path(argv[3]), Path(argv[4]));
    else if (passed && argc == 2) passed = ValidateEditorWorkflows(*layer, window);
#endif
    SDL_Event quit{};
    quit.type = SDL_EVENT_QUIT;
    if (window) SDL_PushEvent(&quit);
    if (passed) layer->OnUpdate(0);
    application.Exit(passed ? 0 : 1);
    application.Run();
    passed = passed && !SceneManager::IsInitialized();
    layer = nullptr;
    std::error_code error;
    if (argc == 2 || modelMode) std::filesystem::remove_all(root, error);
    if (passed) Log::Info("{} GPU host integration passed: saved scene, resize, minimize, input and shutdown", expectsUI ? "Editor" : "Runtime");
    return passed ? 0 : 1;
}
