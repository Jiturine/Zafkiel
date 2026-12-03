#pragma once
#include "Platform/Filesystem/Filesystem.h"
#include "Function/Script/ScriptLanguage.h"
#include <atomic>
#include <filewatch.hpp>

namespace Zafkiel
{
class EditorSceneManager;

// Main-thread coordinator. Neither the language backend nor the renderer owns
// the editor's choice of World or its play/reload lifecycle.
class EditorScriptSession
{
  public:
    EditorScriptSession(EditorSceneManager &scenes, ScriptLanguage &language,
                        Path scriptDirectory, Path libraryDirectory, Path coreAssembly, Path runtimeAssembly = {});
    ~EditorScriptSession();

    bool Initialize();
    bool IsRunning() const;
    bool StartRuntime();
    void UpdateRuntime(float timestep);
    void StopRuntime();
    bool ReloadEditorScripts();
    void WatchScriptFiles();
    void StopWatching();
    // Returns true only when Worlds were rebuilt; UI references must be rebound.
    bool PollScriptChanges();
    bool HasPendingChanges() const;

  private:
    bool CompileScripts();
    Ref<ScriptContext> CreateContext(const std::string &name, bool debugSymbols, bool loadApp);
    static int64 NowNanoseconds();

    EditorSceneManager &scenes;
    ScriptLanguage &language;
    Ref<ScriptContext> editorContext, runtimeContext;
    Path scriptDirectory, libraryDirectory, coreAssembly, appAssembly, runtimeAssembly;
    uint64 assemblyIndex = 0;
    std::atomic<int64> lastScriptChange{0};
    std::unique_ptr<filewatch::FileWatch<std::filesystem::path::string_type>> watcher;
};
}
