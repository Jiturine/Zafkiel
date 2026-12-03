#pragma once

#include "Core/Project/Project.h"
#include "Function/Scene/Scene.h"
#include "Resource/MaterialAsset.h"
#include "Core/Base/GraphicsAPI.h"

namespace Zafkiel
{
class EditorScriptSession;

enum class UnsavedDecision { Save, Discard, Cancel };

// 主线程会话：不创建控件、不操作 GPU；切换前通知宿主解除旧 World 的引用。
class EditorProjectSession
{
  public:
    explicit EditorProjectSession(Path coreAssembly);
    ~EditorProjectSession();
    bool OpenProject(const Path &path);
    bool CloseProject();
    void Shutdown() { CloseUnchecked(); }
    bool OpenScene(AssetHandle handle);
    bool CreateScene(const Path &directory = {});
    bool SaveScene();
    bool SetStartScene(AssetHandle scene);
    bool ImportModel(const Path &source, const Path &destination, ShaderFamily family);
    UUID InstantiateModel(AssetHandle model, UUID parent = UUID{0});
    bool DeleteEntity(UUID entity);
    bool Export(const Path &destination, const Path &runtimeTemplate, GraphicsAPI api);
    bool ConfirmUnsaved();
    bool HasUnsavedChanges() const;
    bool StartRuntime();
    void StopRuntime();
    void Update(float timestep, bool gameInputEnabled);
    bool HasProject() const { return project != nullptr; }
    bool HasScene() const;
    bool IsRunning() const;
    World *GetWorld() const;
    Ref<Project> GetProject() const { return project; }
    const std::string &GetStatus() const { return status; }

    std::function<UnsavedDecision()> confirmUnsaved;
    std::function<void()> beforeSceneChange;
    std::function<void()> beforeProjectClose;
    std::function<void(bool)> changed;

  private:
    void CloseUnchecked();
    void NotifyChanged(bool projectChanged);
    Path coreAssembly;
    Ref<Project> project;
    Scope<EditorScriptSession> scripts;
    std::string savedSnapshot, status;
    bool languageInitialized = false;
};
}
