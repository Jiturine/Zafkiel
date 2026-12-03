#pragma once
#include "Core/Application/Layer.h"
#include "Core/Project/Project.h"
#include "Function/Render/RenderScene.h"
#include "Function/Render/Camera.h"
#include "Platform/PlatformApplication.h"

namespace Zafkiel
{
class PresentPass;
class RHIViewport;
class RuntimeScriptSession;

// 无 UI 的游戏宿主：项目、窗口、逻辑场景和每帧提交的接入点。
class RuntimeLayer final : public Layer, public PlatformApplicationEventHandler
{
  public:
    RuntimeLayer(Ref<Project> project, GraphicsAPI api, Path executableDirectory);
    ~RuntimeLayer() override;
    void OnAttach() override;
    void OnUpdate(float timestep) override;
    void OnDetach() override;
    bool IsReady() const { return ready; }

  private:
    Ref<Project> project;
    GraphicsAPI api;
    Path executableDirectory;
    Ref<PlatformWindow> window;
    Ref<RHIViewport> viewport;
    Scope<PresentPass> presentPass;
    Scope<RuntimeScriptSession> scripts;
    Camera camera;
    RenderSceneHandle renderScene = 0;
    RenderSceneSync sceneSync;
    uint32 renderWidth = 0, renderHeight = 0;
    bool ready = false;
    bool assetsInitialized = false, scenesInitialized = false, languageInitialized = false;
    bool sdlInitialized = false, tasksInitialized = false, platformInitialized = false, rendererInitialized = false;
};

}
