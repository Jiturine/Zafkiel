#include "runtime/Resource/RuntimeAssetManager.h"
#include "runtime/Function/Scene/RuntimeSceneManager.h"
#include "runtime/Function/Script/RuntimeScriptSession.h"
#include "Function/Script/MonoScriptLanguage.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"
#include "Platform/Input/Input.h"
#include "EngineReflGenerate.h"
#include <cstdlib>
#include "../support/CompileScript.h"

using namespace Zafkiel;

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    Reflection::RegisterEngine();
    const Path core = argv[1];
    const Path root = std::filesystem::temp_directory_path() /
        ("zafkiel-runtime-scripts-" + std::to_string(static_cast<uint64>(UUID{})));
    const auto assets = root / "assets";
    FileSystem::SaveText(root / "Probe.cs", R"cs(
using Zafkiel;
public class RuntimeProbe : Script {
    public int starts = 0, updates = 0, stops = 0;
    public bool keyHeld = false, keyPressed = false, keyReleased = false, mouseHeld = false;
    public bool throwOnUpdate = false;
    void OnCreate() { starts++; var p=Position; p.x=10; Position=p; }
    void OnUpdate(float dt) {
        if (throwOnUpdate) throw new System.InvalidOperationException("expected script error");
        updates++; var p=Position; p.x+=dt; Position=p;
        keyHeld=Input.IsKeyDown(KeyCode.W); keyPressed=Input.IsKeyPressed(KeyCode.W);
        keyReleased=Input.IsKeyReleased(KeyCode.W); mouseHeld=Input.IsMouseButtonDown(MouseButton.Left);
    }
    void OnDestroy() { stops++; var p=Position; p.y=99; Position=p; }
}
)cs");
    const Path assembly = root / "Game.dll";
    bool passed = CompileTestScript(core, assembly, root / "Probe.cs");
    FileSystem::SaveText(assets / "main.zaf",
        "1:\n  TransformComponent:\n    position: [0, 0, 0]\n    rotation: [0, 0, 0, 1]\n    scale: [1, 1, 1]\n  Scripts:\n    RuntimeProbe: {}\n");
    const auto metadata = CreateRef<FileAssetMetadata>(AssetHandle{7}, AssetType::Scene, Path("main.zaf"));
    FileSystem::SaveText(assets / "main.zaf.meta", CreateAssetMetadataSerializer(AssetType::Scene)->Serialize(metadata));
    if (!passed || !RuntimeAssetManager::Init(assets)) return 1;
    RuntimeSceneManager::Init();
    MonoScriptLanguage::Init();
    {
        ProjectConfig config;
        config.name = "Runtime script integration";
        config.scriptAssembly = "Game.dll";
        const Project project(config, root / "project.yaml");
        RuntimeScriptSession session(RuntimeSceneManager::Instance(), &MonoScriptLanguage::Instance());
        passed = [&] {
            if (!session.Initialize(project, core) || !session.Start(AssetHandle{7})) return false;
            auto &world = RuntimeSceneManager::Instance().GetActiveScene().GetWorld();
            auto entity = world.GetEntityByUUID(UUID{1});
            auto script = world.GetScriptSystem().GetScript(UUID{1}, "RuntimeProbe");
            if (!script || script->GetFieldValue("starts") != ScriptValue(int32(1)) ||
                entity.GetComponent<TransformComponent>().position.x != 10) return false;
            SDL_Event event{};
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.key = SDLK_W;
            Input::ProcessEvent(event);
            event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
            event.button.button = SDL_BUTTON_LEFT;
            Input::ProcessEvent(event);
            session.Update(0.25f);
            if (script->GetFieldValue("keyHeld") != ScriptValue(true) ||
                script->GetFieldValue("keyPressed") != ScriptValue(true) ||
                script->GetFieldValue("mouseHeld") != ScriptValue(true) ||
                entity.GetComponent<TransformComponent>().position.x != 10.25f) return false;
            Input::ClearState();
            event = {};
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.key = SDLK_W;
            event.key.repeat = true;
            Input::ProcessEvent(event);
            session.Update(0.1f);
            if (script->GetFieldValue("keyPressed") != ScriptValue(false)) return false;
            event.type = SDL_EVENT_KEY_UP;
            Input::ProcessEvent(event);
            session.Update(0.1f);
            if (script->GetFieldValue("keyHeld") != ScriptValue(false) ||
                script->GetFieldValue("keyReleased") != ScriptValue(true)) return false;
            script->SetFieldValue("throwOnUpdate", ScriptValue(true));
            session.Update(0.1f);
            script->SetFieldValue("throwOnUpdate", ScriptValue(false));
            session.Stop();
            if (RuntimeSceneManager::Instance().HasScene() ||
                script->GetFieldValue("stops") != ScriptValue(int32(1))) return false;
            return true;
        }();
    }
    RuntimeSceneManager::Destroy();
    MonoScriptLanguage::Destroy();
    RuntimeAssetManager::Destroy();
    std::error_code error;
    std::filesystem::remove_all(root, error);
    if (passed) Log::Info("Runtime script integration passed: precompiled assembly, active scene, input and lifecycle");
    else Log::Error("Runtime script integration failed");
    return passed ? 0 : 1;
}
