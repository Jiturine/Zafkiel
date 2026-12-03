#pragma once
#include "Function/Scene/SceneManager.h"
#include <span>

namespace Zafkiel 
{

class EditorSceneManager final : public SceneManager 
{
  public:
    static void Init()
    {
        instance = new EditorSceneManager;
        SceneManager::instancePtr = instance;
    }
    static void Destroy()
    {
        delete instance;
        instance = nullptr;
        SceneManager::instancePtr = nullptr;
    }

    static EditorSceneManager &Instance() { return *instance; }

    virtual Scene &GetActiveScene() const override
    {
        return runtimeScene ? *runtimeScene : *scenes[activeSceneIndex];
    }

    Scene &GetEditorScene() const { return *scenes[activeSceneIndex]; }
    bool HasEditorScene() const { return activeSceneIndex >= 0; }
    std::span<const Scope<Scene>> GetEditorScenes() const { return scenes; }
    Ref<ScriptContext> GetScriptContext() const { return scriptContext; }
    // Initial binding only; existing Worlds require RebuildEditorScenes.
    bool SetScriptContext(const Ref<ScriptContext> &context)
    {
        if (!scenes.empty() || runtimeScene) return false;
        scriptContext = context;
        return true;
    }

    void ReplaceEditorScene(Scope<Scene> scene)
    {
        scenes[activeSceneIndex] = MoveTemp(scene);
    }

    void ReplaceEditorScene(Scope<Scene> scene, AssetHandle handle)
    {
        if (!HasEditorScene()) { AddScene(MoveTemp(scene), handle); return; }
        scenes[activeSceneIndex] = MoveTemp(scene);
        sceneHandles[activeSceneIndex] = handle;
    }

    void SetRuntimeScene(Scope<Scene> scene) { runtimeScene = MoveTemp(scene); }
    void ClearRuntimeScene() { runtimeScene = nullptr; }
    bool HasRuntimeScene() const { return runtimeScene != nullptr; }
    
    Scene *OpenScene(AssetHandle handle);
    Scene &AddScene(Scope<Scene> scene, AssetHandle handle = AssetHandle{0});
    bool SaveScene(const Path &path = {});
    AssetHandle GetEditorSceneHandle() const { return sceneHandles[activeSceneIndex]; }
    // Preserve every editor World before replacing the shared script domain.
    bool RebuildEditorScenes(const Ref<ScriptContext> &context);

  private:
    inline static EditorSceneManager *instance = nullptr;

    int activeSceneIndex = -1;
    Ref<ScriptContext> scriptContext;
    std::vector<Scope<Scene>> scenes;
    std::vector<AssetHandle> sceneHandles;
    Scope<Scene> runtimeScene;
};

}
