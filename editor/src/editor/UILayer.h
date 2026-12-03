#pragma once
#include "Core/Application/Layer.h"
#include "Core/Base/GraphicsAPI.h"
#include "Function/Render/RenderScene.h"
#include "editor/Function/UI/EditorPanel.h"
#include "editor/Project/EditorProjectSession.h"

namespace Zafkiel
{
class EditorRoot;
class Window;
class RHIViewport;
class UIPass;
class Widget;
struct ProjectDialogState;
enum class EditorDialogAction;

class UILayer : public Layer
{
  public:
    explicit UILayer(GraphicsAPI api = GraphicsAPI::Vulkan, Path projectPath = {});
    ~UILayer() override;
    void OnAttach() override;
    void OnDetach() override;
    void OnUpdate(float timestep) override;
    bool IsReady() const { return editorRoot.get() != nullptr; }
    Ref<EditorRoot> GetEditorRoot() const;
    EditorProjectSession &GetProjectSession() { return *session; }

  private:
    void BuildEditorUI();
    Ref<Widget> CreatePanel(EditorPanelType type, EditorPanelID id);
    void ClosePanelResources(EditorPanelType type, const Ref<Widget> &panel);
    void BeforeSceneChange();
    void SessionChanged(bool projectChanged);
    void SelectEntity(UUID entity);
    void ShowOpenProject();
    void ShowDialog(EditorDialogAction action, Path destination = {}, ShaderFamily family = ShaderFamily::PBR);
    UnsavedDecision ConfirmUnsaved();
    void RequestExit();
    void RenderFrame();

    GraphicsAPI graphicsAPI;
    Path startupProjectPath;
    Ref<RHIViewport> viewport;
    Scope<UIPass> uiPass;
    std::vector<Ref<Window>> windows;
    Ref<EditorRoot> editorRoot;
    Scope<EditorProjectSession> session;
    std::shared_ptr<ProjectDialogState> projectDialog;
    RenderSceneSync sceneSync;
    RenderSceneHandle renderScene = 0;
    UUID selectedEntity{0};
    AssetHandle lastScene{0};
    uint64 nextPickToken = 0, latestPickToken = 0;
    uint64 projectRevision = 0;
    bool updatingSelection = false;
    bool exitRequested = false;
};
}
