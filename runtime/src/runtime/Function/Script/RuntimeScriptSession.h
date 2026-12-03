#pragma once
#include "Function/Script/ScriptLanguage.h"
#include "Core/Project/Project.h"

namespace Zafkiel
{
class RuntimeSceneManager;

// 只加载预编译程序集和驱动生命周期，不编译、不监听文件、不维护 Editor 域。
class RuntimeScriptSession
{
  public:
    explicit RuntimeScriptSession(RuntimeSceneManager &scenes, ScriptLanguage *language = nullptr)
        : scenes(scenes), language(language) {}
    ~RuntimeScriptSession();
    bool Initialize(const Project &project, const Path &coreAssembly);
    bool Start(AssetHandle scene);
    void Update(float timestep);
    void Stop();
    bool IsRunning() const { return running; }
    Ref<ScriptContext> GetContext() const { return context; }

  private:
    RuntimeSceneManager &scenes;
    ScriptLanguage *language = nullptr;
    Ref<ScriptContext> context;
    bool running = false;
};

}
