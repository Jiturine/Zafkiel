#include "editor/UILayer.h"
#include "Core/Application/Application.h"
#include "EditorReflGenerate.h"
#include "EngineReflGenerate.h"
#include "editor/Project/ProjectManager.h"
#include "editor/Resource/EditorAssetManager.h"
using namespace Zafkiel;

namespace
{
int ImportModel(const Path &modelPath, ShaderFamily shaderFamily, const Path &startupProject)
{
    Reflection::RegisterEditor();
    Reflection::RegisterEngine();

    ProjectManager::Init();
    const Ref<Project> project = ProjectManager::OpenProject(startupProject);
    if (!project) { ProjectManager::Destroy(); return 1; }

    EditorAssetManager::Init();
    const bool registered = EditorAssetManager::Instance().RegisterAssets(project->GetAssetDirectory());
    const AssetHandle handle = !registered ? AssetHandle{0} : modelPath.is_absolute()
        ? EditorAssetManager::Instance().ImportModelFile(modelPath, {}, shaderFamily)
        : EditorAssetManager::Instance().ImportModel(modelPath, shaderFamily);
    const bool loaded = static_cast<uint64>(handle) != 0 && EditorAssetManager::Instance().LoadAsset(handle);
    if (!loaded)
        Log::Error("Imported model failed dependency validation: {}", modelPath.string());
    else
        Log::Info("Imported model '{}' as asset {}", modelPath.string(), static_cast<uint64>(handle));

    EditorAssetManager::Destroy();
    ProjectManager::Destroy();
    return loaded ? 0 : 1;
}
}

int main(int argc, char **argv)
{
    GraphicsAPI graphicsAPI = GraphicsAPI::OpenGL;
    std::optional<Path> importModelPath;
    Path startupProject;
    ShaderFamily importShaderFamily = ShaderFamily::PBR;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view argument = argv[i];
        if (argument == "--opengl") graphicsAPI = GraphicsAPI::OpenGL;
        else if (argument == "--vulkan") graphicsAPI = GraphicsAPI::Vulkan;
        else if (argument == "--project")
        {
            if (++i >= argc) { Log::Error("--project requires a configuration file"); return 1; }
            std::error_code error;
            startupProject = std::filesystem::absolute(Path(argv[i]), error);
            if (error) return 1;
        }
        else if (argument == "--import-model")
        {
            if (++i >= argc) { Log::Error("--import-model requires an asset-relative path"); return 1; }
            importModelPath = Path(argv[i]);
        }
        else if (argument == "--shader-family=pbr") importShaderFamily = ShaderFamily::PBR;
        else if (argument == "--shader-family=blinn-phong") importShaderFamily = ShaderFamily::BlinnPhong;
        else if (argument == "--shader-family=unlit") importShaderFamily = ShaderFamily::Unlit;
        else { Log::Error("Unknown editor argument: {}", argument); return 1; }
    }
    if (importModelPath)
    {
        if (startupProject.empty()) { Log::Error("CLI import requires --project <project.yaml>; use the asset browser for interactive import"); return 1; }
        return ImportModel(*importModelPath, importShaderFamily, startupProject);
    }

    auto &app = Application::Instance();
    app.PushLayer(CreateRef<UILayer>(graphicsAPI, startupProject));
    app.Run();
    return app.GetExitCode();
}
