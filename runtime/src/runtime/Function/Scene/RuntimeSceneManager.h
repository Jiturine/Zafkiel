#pragma once
#include "Function/Scene/SceneManager.h"
#include "Function/Render/Camera.h"

namespace Zafkiel
{

// 只持有逻辑 Scene；渲染线程的 RenderScene 仍由 Renderer 持有。
class RuntimeSceneManager final : public SceneManager
{
  public:
    static bool Init();
    static void Destroy();
    static RuntimeSceneManager &Instance() { return *instance; }

    Scene &GetActiveScene() const override { return *scene; }
    bool HasScene() const { return scene != nullptr; }
    bool OpenScene(AssetHandle handle, const Ref<ScriptContext> &context = {});
    void CloseScene();
    bool UpdateMainCamera(Camera &camera, uint32 width, uint32 height);

  private:
    inline static RuntimeSceneManager *instance = nullptr;
    Scope<Scene> scene;
    UUID mainCameraEntity = UUID{0};
};

}
