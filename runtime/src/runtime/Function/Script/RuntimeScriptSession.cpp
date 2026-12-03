#include "runtime/Function/Script/RuntimeScriptSession.h"
#include "runtime/Function/Scene/RuntimeSceneManager.h"
#include "Function/Script/ScriptGlue.h"

namespace Zafkiel
{

RuntimeScriptSession::~RuntimeScriptSession() { Stop(); }

bool RuntimeScriptSession::Initialize(const Project &project, const Path &coreAssembly)
{
    Stop();
    const auto assembly = project.GetScriptAssembly();
    if (assembly.empty()) return true;
    if (!language)
    {
        Log::Error("A script language is required when the project configures a game assembly");
        return false;
    }
    std::error_code error;
    if (!std::filesystem::is_regular_file(assembly, error) || error)
    {
        Log::Error("Game script assembly is missing; compile it in the Editor first: {}", assembly.string());
        return false;
    }
    ScriptGlue::RegisterComponents();
    context = language->CreateContext({"Game scripts", false});
    if (!context || !context->LoadCoreAssembly(coreAssembly) || !context->LoadAppAssembly(assembly))
    {
        Stop();
        return false;
    }
    return true;
}

bool RuntimeScriptSession::Start(AssetHandle scene)
{
    if (running || !scenes.OpenScene(scene, context)) return false;
    // 场景已成为活动场景，OnCreate 中的实体调用才能找到正确的 World。
    scenes.GetActiveScene().GetWorld().GetScriptSystem().OnStart();
    running = true;
    return true;
}

void RuntimeScriptSession::Update(float timestep)
{
    if (running) scenes.GetActiveScene().GetWorld().GetScriptSystem().OnUpdate(timestep);
}

void RuntimeScriptSession::Stop()
{
    if (scenes.HasScene())
    {
        auto &scripts = scenes.GetActiveScene().GetWorld().GetScriptSystem();
        if (running) scripts.OnStop();
        scripts.Clear();
        scenes.CloseScene();
    }
    running = false;
    // 先释放 World 和所有脚本实例，再释放上下文与语言后端。
    context = nullptr;
}

}
