#include "editor/Function/Script/EditorScriptSession.h"
#include "editor/Function/Scene/EditorSceneManager.h"
#include <chrono>
#include <SDL3/SDL_process.h>

namespace Zafkiel
{
EditorScriptSession::EditorScriptSession(EditorSceneManager &scenes, ScriptLanguage &language,
    Path scriptDirectory, Path libraryDirectory, Path coreAssembly, Path runtimeAssembly)
    : scenes(scenes), language(language), scriptDirectory(MoveTemp(scriptDirectory)),
      libraryDirectory(MoveTemp(libraryDirectory)), coreAssembly(MoveTemp(coreAssembly)),
      runtimeAssembly(MoveTemp(runtimeAssembly)) {}

EditorScriptSession::~EditorScriptSession()
{
    StopWatching();
    StopRuntime();
}

bool EditorScriptSession::Initialize()
{
    const bool compiled = CompileScripts();
    editorContext = CreateContext("Editor scripts", false, compiled);
    return editorContext && scenes.SetScriptContext(editorContext) && compiled;
}

Ref<ScriptContext> EditorScriptSession::CreateContext(const std::string &name, bool debugSymbols, bool loadApp)
{
    auto context = language.CreateContext({name, debugSymbols});
    if (!context || !context->LoadCoreAssembly(coreAssembly) ||
        (loadApp && !context->LoadAppAssembly(appAssembly))) return nullptr;
    return context;
}

bool EditorScriptSession::CompileScripts()
{
    std::error_code error;
    std::filesystem::create_directories(libraryDirectory, error);
    if (error)
    {
        Log::Error("Cannot create script library directory: {}", error.message());
        return false;
    }
    const Path output = libraryDirectory / std::format("AppAssembly_{}.dll", assemblyIndex++);
    std::vector<std::string> files;
    for (std::filesystem::recursive_directory_iterator it(scriptDirectory, error), end; !error && it != end; it.increment(error))
    {
        if (it->is_directory(error) && (it->path().filename() == "obj" || it->path().filename() == "bin"))
            it.disable_recursion_pending();
        else if (it->is_regular_file(error) && it->path().extension() == ".cs") files.push_back(it->path().string());
    }
    if (error || files.empty()) { Log::Error("No readable C# sources in {}", scriptDirectory.string()); return false; }
    std::ranges::sort(files);
    std::vector<std::string> arguments{ZAFKIEL_CSC_PATH, "-target:library", "-debug:portable",
        "-r:" + coreAssembly.string(), "-out:" + output.string()};
    arguments.insert(arguments.end(), files.begin(), files.end());
    std::vector<const char *> args;
    for (const auto &argument : arguments) args.push_back(argument.c_str());
    args.push_back(nullptr);
    // 直接传参数，不经 shell 展开项目路径；同时支持嵌套脚本目录和含空格的文件名。
    Log::Info("Compiling {} script files", files.size());
    auto *process = SDL_CreateProcess(args.data(), false);
    int exitCode = -1;
    const bool compiled = process && SDL_WaitProcess(process, true, &exitCode) && exitCode == 0;
    if (process) SDL_DestroyProcess(process);
    if (!compiled)
    {
        Log::Error("Script compilation failed; keeping the existing script domain and scenes");
        return false;
    }
    if (!runtimeAssembly.empty())
    {
        // Editor 的热重载继续使用唯一文件名，Runtime 使用配置中固定的发布路径。
        std::filesystem::create_directories(runtimeAssembly.parent_path(), error);
        if (!error) std::filesystem::copy_file(output, runtimeAssembly, std::filesystem::copy_options::overwrite_existing, error);
        if (error)
        {
            Log::Error("Cannot publish runtime script assembly '{}': {}", runtimeAssembly.string(), error.message());
            return false;
        }
    }
    appAssembly = output;
    return true;
}

bool EditorScriptSession::IsRunning() const { return scenes.HasRuntimeScene(); }

bool EditorScriptSession::StartRuntime()
{
    if (IsRunning()) return false;
    if (appAssembly.empty())
    {
        Log::Error("Cannot start runtime before scripts compile successfully");
        return false;
    }
    const std::string snapshot = scenes.GetEditorScene().Serialize();
    runtimeContext = CreateContext("Play scripts", true, true);
    if (!runtimeContext) return false;
    scenes.SetRuntimeScene(CreateScope<Scene>(snapshot, runtimeContext));
    // Set the active scene before callbacks can resolve script Entity/World APIs.
    scenes.GetActiveScene().GetWorld().GetScriptSystem().OnStart();
    return true;
}

void EditorScriptSession::UpdateRuntime(float timestep)
{
    if (IsRunning()) scenes.GetActiveScene().GetWorld().GetScriptSystem().OnUpdate(timestep);
}

void EditorScriptSession::StopRuntime()
{
    if (!IsRunning()) return;
    auto &scripts = scenes.GetActiveScene().GetWorld().GetScriptSystem();
    // OnDestroy still needs the runtime World and Mono domain to be alive.
    scripts.OnStop();
    scripts.Clear();
    scenes.ClearRuntimeScene();
    runtimeContext = nullptr;
}

bool EditorScriptSession::ReloadEditorScripts()
{
    if (IsRunning()) return false;
    lastScriptChange.exchange(0); // Consume edits preceding a manual reload as well.
    // Compile before destroying instances, so syntax errors do not erase edits.
    const Path previousAssembly = appAssembly;
    if (!CompileScripts()) return false;
    auto replacement = CreateContext("Editor scripts", false, true);
    if (!replacement || !scenes.RebuildEditorScenes(replacement))
    {
        appAssembly = previousAssembly;
        return false;
    }
    editorContext = replacement;
    return true;
}

int64 EditorScriptSession::NowNanoseconds()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

void EditorScriptSession::WatchScriptFiles()
{
    StopWatching();
    watcher = std::make_unique<filewatch::FileWatch<std::filesystem::path::string_type>>(
        scriptDirectory.native(), [this](const auto &path, filewatch::Event event) {
            if (Path(path).extension() == ".cs" &&
                (event == filewatch::Event::modified || event == filewatch::Event::added ||
                 event == filewatch::Event::removed || event == filewatch::Event::renamed_new ||
                 event == filewatch::Event::renamed_old))
                lastScriptChange.store(NowNanoseconds());
        });
}

void EditorScriptSession::StopWatching()
{
    watcher.reset(); // Join the watcher before its captured session can disappear.
    lastScriptChange.store(0);
}

bool EditorScriptSession::PollScriptChanges()
{
    // Preserve a pending edit during play and reload only after play stops.
    if (IsRunning()) return false;
    int64 changed = lastScriptChange.load();
    if (!changed || NowNanoseconds()-changed < 100'000'000) return false;
    if (!lastScriptChange.compare_exchange_strong(changed, 0)) return false;
    return ReloadEditorScripts();
}

bool EditorScriptSession::HasPendingChanges() const
{
    const auto changed = lastScriptChange.load();
    return changed && NowNanoseconds() - changed >= 100'000'000;
}
}
