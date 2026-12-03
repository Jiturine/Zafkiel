#include "editor/Project/ProjectExporter.h"
#include "Resource/AssetMetadataSerializers/AssetMetadataSerializer.h"
#include "Function/Scene/Scene.h"
#include "EngineReflGenerate.h"
#include <SDL3/SDL_process.h>
#include <SDL3/SDL_properties.h>
#include <chrono>
#include <thread>
#include <cstdlib>
#include "../support/CompileScript.h"

using namespace Zafkiel;

int main(int argc, char **argv)
{
    if (argc != 3 || (std::string_view(argv[2]) != "--opengl" && std::string_view(argv[2]) != "--vulkan")) return 1;
    Reflection::RegisterEngine();
    const Path runtimeTemplate = std::filesystem::absolute(Path(argv[1]));
    const Path root = std::filesystem::temp_directory_path() / ("zafkiel-export-gpu-" + std::to_string(static_cast<uint64>(UUID{})));
    const Path source = root / "source project";
    const Path working = root / "unrelated working directory";
    const Path output = root / "published";
    const Path relocated = root / "relocated game";
    std::filesystem::create_directories(working);
    FileSystem::SaveText(source / "ExportProbe.cs", R"cs(
using System;
using System.IO;
using Zafkiel;
public class ExportProbe : Script {
    int frames;
    void OnUpdate(float dt) {
        if (++frames == 3) File.WriteAllText("ready.txt", typeof(object).Assembly.Location);
    }
    void OnDestroy() { File.WriteAllText("stopped.txt", "graceful shutdown"); }
}
)cs");
    bool passed = CompileTestScript(runtimeTemplate / "ScriptCore.dll", source / "Game.dll", source / "ExportProbe.cs");
    Scene scene("{}");
    CameraComponent camera;
    camera.isMainCamera = true;
    auto entity = scene.GetWorld().SpawnEntity(TransformComponent{vec3(0, 0, 4)}, camera);
    auto yaml = YAML::Load(scene.Serialize());
    yaml[static_cast<uint64>(entity.GetUUID())]["Scripts"]["ExportProbe"] = YAML::Node(YAML::NodeType::Map);
    YAML::Emitter emitter;
    emitter << yaml;
    FileSystem::SaveText(source / "assets/main.zaf", emitter.c_str());
    auto metadata = CreateRef<FileAssetMetadata>(AssetHandle{1}, AssetType::Scene, Path("main.zaf"));
    FileSystem::SaveText(source / "assets/main.zaf.meta", CreateAssetMetadataSerializer(AssetType::Scene)->Serialize(metadata));
    ProjectConfig config;
    config.name = "Export runtime regression";
    config.startScene = AssetHandle{1};
    config.scriptAssembly = "Game.dll";
    config.windowWidth = 320;
    config.windowHeight = 240;
    Project project(config, source / "project.yaml");
    std::string message;
    const auto api = std::string_view(argv[2]) == "--opengl" ? GraphicsAPI::OpenGL : GraphicsAPI::Vulkan;
    passed = passed && project.Save() && ExportProject(project, runtimeTemplate, output, api, message);
    if (passed)
    {
        // 原项目离线、发布目录改名，当前目录也与游戏无关；子进程不传任何启动参数。
        std::filesystem::rename(source, root / "offline source");
        std::filesystem::rename(output, relocated);
#ifdef _WIN32
        const auto executable = (relocated / "runtime.exe").string();
#else
        const auto executable = (relocated / "runtime").string();
#endif
        const char *args[] = {executable.c_str(), nullptr};
        const auto props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, args);
        SDL_SetStringProperty(props, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, working.string().c_str());
        auto *process = SDL_CreateProcessWithProperties(props);
        SDL_DestroyProperties(props);
        passed = process != nullptr;
        if (process)
        {
            int code = -1;
            bool exited = false;
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
            while (!std::filesystem::exists(working / "ready.txt") && std::chrono::steady_clock::now() < deadline)
            {
                if (SDL_WaitProcess(process, false, &code)) { exited = true; break; }
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            passed = !exited && std::filesystem::exists(working / "ready.txt") &&
                FileSystem::ReadText(working / "ready.txt").find(relocated.string() + "/lib/mono/4.5/mscorlib.dll") != std::string::npos;
            if (!exited) SDL_KillProcess(process, false);
            const auto stopDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            while (!(exited = SDL_WaitProcess(process, false, &code)) && std::chrono::steady_clock::now() < stopDeadline)
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            if (!exited) { SDL_KillProcess(process, true); SDL_WaitProcess(process, true, &code); }
            passed = passed && exited && code == 0 && std::filesystem::exists(working / "stopped.txt");
            SDL_DestroyProcess(process);
        }
    }
    std::error_code error;
    std::filesystem::remove_all(root, error);
    if (passed) Log::Info("Exported runtime passed: relocation, no arguments, isolated working directory, bundled Mono, rendering and graceful exit");
    else Log::Error("Exported runtime regression failed: {}", message);
    return passed ? 0 : 1;
}
