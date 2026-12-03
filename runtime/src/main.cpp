#include "runtime/Function/RuntimeLayer.h"
#include "Core/Application/Application.h"
#include "EngineReflGenerate.h"

int main(int argc, char **argv)
{
    using namespace Zafkiel;
    const char *base = SDL_GetBasePath();
    if (!base) { Log::Error("Cannot locate runtime executable: {}", SDL_GetError()); return 1; }
    const Path executableDirectory = base;
    Path projectPath = executableDirectory / "project.yaml";
    std::optional<GraphicsAPI> overrideAPI;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view argument = argv[i];
        if (argument == "--help")
        {
            std::cout << "runtime [--project <project.yaml>] [--vulkan | --opengl]\n";
            return 0;
        }
        if (argument == "--project" && i + 1 < argc) projectPath = argv[++i];
        else if (argument == "--vulkan") overrideAPI = GraphicsAPI::Vulkan;
        else if (argument == "--opengl") overrideAPI = GraphicsAPI::OpenGL;
        else { Log::Error("Unknown or incomplete runtime argument: {}", argument); return 1; }
    }
    Reflection::RegisterEngine();
    const auto project = Project::Load(projectPath);
    if (!project) return 1;
    const auto api = overrideAPI.value_or(project->GetConfig().graphicsAPI == "OpenGL" ? GraphicsAPI::OpenGL : GraphicsAPI::Vulkan);
    auto &application = Application::Instance();
    application.PushLayer(CreateRef<RuntimeLayer>(project, api, executableDirectory));
    application.Run();
    return application.GetExitCode();
}
