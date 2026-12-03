#include "editor/Function/Script/EditorScriptSession.h"
#include "Function/Script/MonoScriptLanguage.h"
#include "editor/Function/Scene/EditorSceneManager.h"
#include "Function/Script/ScriptGlue.h"
#include "Function/Scene/Components.h"
#include "EngineReflGenerate.h"
#include "EditorReflGenerate.h"
#include <chrono>
#include <thread>

namespace Zafkiel
{
bool ValidateEditorScriptSession(const Path &coreAssembly)
{
    // Isolated fixture: never edit the project's scripts or scene assets.
    const Path directory = std::filesystem::temp_directory_path() /
        std::format("zafkiel-script-session-{}", static_cast<uint64>(UUID{}));
    const Path scriptsDirectory = directory / "scripts";
    std::filesystem::create_directories(scriptsDirectory);
    const Path source = scriptsDirectory / "Probe.cs";
    const std::string code = R"cs(
using Zafkiel;
public static class ProbeSequence { public static int next = 0; }
public class LifecycleProbe : Script {
    public int ordinal = ++ProbeSequence.next;
    public int updates = 0;
    public int starts = 0;
    public bool hasTransform = false;
    void OnCreate() { starts++; hasTransform = HasComponent<Transform>(); }
    void OnUpdate(float timestep) { updates++; var p=Position; p.x+=timestep; Position=p; }
    void OnDestroy() { Log.Info("LifecycleProbe OnDestroy"); }
}
)cs";
    FileSystem::SaveText(source, code);
    ScriptGlue::RegisterComponents();
    MonoScriptLanguage::Init();
    auto &language = MonoScriptLanguage::Instance();
    EditorSceneManager::Init();
    auto &scenes = EditorSceneManager::Instance();
    bool passed = false;
    {
        const auto runtimeAssembly = directory / "runtime" / "Game.dll";
        EditorScriptSession session(scenes, language, scriptsDirectory, directory / "library", coreAssembly, runtimeAssembly);
        passed = [&]() {
            if (!session.Initialize()) return false;
            if (!std::filesystem::is_regular_file(runtimeAssembly)) return false;
            // Generic contexts do not require an editor/runtime role or an
            // active Scene. Static state is isolated and native calls restore
            // the calling domain even when contexts are interleaved.
            {
                MonoDomain *caller = mono_domain_get();
                auto one = language.CreateContext({"Independent A", false});
                auto two = language.CreateContext({"Independent B", false});
                const Path assembly = directory / "library" / "AppAssembly_0.dll";
                if (!one || !two || !one->LoadCoreAssembly(coreAssembly) ||
                    !two->LoadCoreAssembly(coreAssembly) || !one->LoadAppAssembly(assembly) ||
                    !two->LoadAppAssembly(assembly) || mono_domain_get()!=caller) return false;
                auto type = one->FindScript("LifecycleProbe");
                auto a = type->CreateInstance(UUID{});
                auto b = two->FindScript("LifecycleProbe")->CreateInstance(UUID{});
                auto c = type->CreateInstance(UUID{});
                if (!a || !b || !c || a->GetFieldValue("ordinal")!=ScriptValue(int32_t(1)) ||
                    b->GetFieldValue("ordinal")!=ScriptValue(int32_t(1)) ||
                    c->GetFieldValue("ordinal")!=ScriptValue(int32_t(2))) return false;
                one = nullptr; // Retained instances keep their environment alive.
                if (!a->SetFieldValue("updates", int32_t(23)) ||
                    a->GetFieldValue("updates")!=ScriptValue(int32_t(23))) return false;
                a = nullptr;
                c = nullptr;
                if (type->CreateInstance(UUID{})) return false; // Expired context fails safely.
                if (mono_domain_get()!=caller) return false;
            }
            Scene &first = scenes.AddScene(CreateScope<Scene>("{}", scenes.GetScriptContext()));
            const auto a = first.GetWorld().SpawnEntity(TransformComponent{});
            const UUID firstId = a.GetUUID();
            {
                auto script = first.GetWorld().GetScriptSystem().AddScript(a, "LifecycleProbe");
                if (!script || !script->SetFieldValue("updates", int32_t(7))) return false;
            }
            Scene &second = scenes.AddScene(CreateScope<Scene>("{}", scenes.GetScriptContext()));
            const auto b = second.GetWorld().SpawnEntity(TransformComponent{});
            const UUID secondId = b.GetUUID();
            {
                auto script = second.GetWorld().GetScriptSystem().AddScript(b, "LifecycleProbe");
                if (!script || !script->SetFieldValue("updates", int32_t(11))) return false;
            }
            if (!session.StartRuntime() || !session.IsRunning()) return false;
            if (first.GetWorld().GetScriptSystem().GetContext() ==
                scenes.GetActiveScene().GetWorld().GetScriptSystem().GetContext()) return false;
            // Type resolution for an editor World remains editor-bound during play.
            {
                auto entity = first.GetWorld().SpawnEntity(TransformComponent{});
                if (!first.GetWorld().GetScriptSystem().AddScript(entity, "LifecycleProbe")) return false;
                first.GetWorld().DestroyEntity(entity);
            }
            session.UpdateRuntime(0.25f);
            {
                auto script = scenes.GetActiveScene().GetWorld().GetScriptSystem().GetScript(secondId,"LifecycleProbe");
                if (!script || script->GetFieldValue("starts") != ScriptValue(int32_t(1)) ||
                    script->GetFieldValue("updates") != ScriptValue(int32_t(12)) ||
                    script->GetFieldValue("hasTransform") != ScriptValue(true)) return false;
            }
            if (session.ReloadEditorScripts()) return false; // Play must not replace editor Worlds.
            session.StopRuntime();
            if (session.IsRunning() || &scenes.GetActiveScene() != &second) return false;
            {
                auto script = second.GetWorld().GetScriptSystem().GetScript(secondId,"LifecycleProbe");
                if (!script || script->GetFieldValue("updates") != ScriptValue(int32_t(11))) return false;
            }
            // Both opened editor Worlds must be detached from the old domain.
            if (!session.ReloadEditorScripts()) return false;
            // Do not dereference old Scene references after a successful rebuild.
            {
                auto firstScript = scenes.GetEditorScenes()[0]->GetWorld().GetScriptSystem().GetScript(firstId,"LifecycleProbe");
                if (!firstScript || firstScript->GetFieldValue("updates") != ScriptValue(int32_t(7))) return false;
                auto script = scenes.GetEditorScene().GetWorld().GetScriptSystem().GetScript(secondId,"LifecycleProbe");
                if (!script || script->GetFieldValue("updates") != ScriptValue(int32_t(11))) return false;
            }
            Scene *unchanged = &scenes.GetEditorScene();
            FileSystem::SaveText(source, "intentionally invalid C# source");
            if (session.ReloadEditorScripts() || &scenes.GetEditorScene()!=unchanged ||
                !scenes.GetScriptContext()->HasScript("LifecycleProbe")) return false;
            // Failed compilation must not replace the last runnable assembly.
            if (!session.StartRuntime()) return false;
            session.UpdateRuntime(0.1f);
            session.StopRuntime();
            FileSystem::SaveText(source, code);
            if (!session.ReloadEditorScripts()) return false;
            // Filewatch callbacks may only request work, never rebuild Worlds.
            session.WatchScriptFiles();
            if (!session.StartRuntime()) return false;
            FileSystem::SaveText(source, code + "\n");
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            if (session.PollScriptChanges()) return false;
            session.StopRuntime();
            for (int retry=0; retry<20; ++retry)
            {
                if (session.PollScriptChanges()) return true;
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            return false;
        }();
    }
    EditorSceneManager::Destroy(); // Release every World before its language backend.
    MonoScriptLanguage::Destroy();
    std::error_code cleanupError;
    std::filesystem::remove_all(directory, cleanupError);
    if (cleanupError) Log::Warn("Could not remove script test fixture: {}", cleanupError.message());
    if (passed) Log::Info("Script session validation passed: independent contexts, domain restoration, retained instance lifetime, lifecycle, World isolation, multi-scene reload, compile failure recovery, deferred filewatch reload");
    else Log::Error("Script session validation failed");
    return passed;
}
}

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    Zafkiel::Reflection::RegisterEngine();
    Zafkiel::Reflection::RegisterEditor();
    return Zafkiel::ValidateEditorScriptSession(Zafkiel::Path(argv[1])) ? 0 : 1;
}
