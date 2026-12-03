#include "editor/Project/ProjectExporter.h"
#include "Resource/FileAssetManager.h"

namespace Zafkiel
{
namespace
{
bool Contains(const Path &root, const Path &path)
{
    const auto relative = path.lexically_relative(root);
    return !relative.empty() && *relative.begin() != "..";
}

bool CopyTree(const Path &source, const Path &destination, std::string &message)
{
    std::error_code error;
    std::filesystem::create_directories(destination, error);
    for (std::filesystem::recursive_directory_iterator it(source, error), end; !error && it != end; it.increment(error))
    {
        const Path resolved = std::filesystem::canonical(it->path(), error);
        if (error) break;
        if (!Contains(source, resolved) || (it->is_symlink(error) && it->is_directory(error)))
        {
            message = "导出不允许目录链接或指向目录外的链接：" + it->path().string();
            return false;
        }
        const Path output = destination / it->path().lexically_relative(source);
        if (it->is_directory(error)) std::filesystem::create_directories(output, error);
        else if (it->is_regular_file(error)) std::filesystem::copy_file(resolved, output, error);
        else { message = "导出遇到非普通文件：" + it->path().string(); return false; }
    }
    if (error) message = "复制发布文件失败：" + error.message();
    return !error;
}
}

bool ExportProject(const Project &project, const Path &runtimeTemplate, const Path &destination,
                   GraphicsAPI api, std::string &message)
{
    message.clear();
    auto fail = [&](std::string reason) { message = MoveTemp(reason); Log::Error("Export failed: {}", message); return false; };
    if (api != GraphicsAPI::OpenGL && api != GraphicsAPI::Vulkan) return fail("不支持的发布渲染后端");
    std::error_code error;
    const Path output = std::filesystem::weakly_canonical(destination, error);
    if (destination.empty() || error || output.filename().empty()) return fail("导出目录无效");
    const Path source = std::filesystem::canonical(project.GetRootDirectory(), error);
    if (error) return fail("项目目录无效");
    const Path assets = std::filesystem::canonical(project.GetAssetDirectory(), error);
    if (error) return fail("项目资产目录无效");
    const Path runtime = std::filesystem::canonical(runtimeTemplate, error);
    if (error) return fail("找不到 Runtime 模板，请构建带 Runtime 的 Editor");
    for (const auto &input : {source, assets, runtime})
        if (Contains(input, output) || Contains(output, input)) return fail("导出目录不能与项目、资产或 Runtime 模板目录重叠");
    const bool existed = std::filesystem::exists(output, error);
    if (error || (existed && (!std::filesystem::is_directory(output, error) || !std::filesystem::is_empty(output, error))) || error)
        return fail("请选择空目录，导出不会覆盖已有文件");
#ifdef _WIN32
    const auto executable = runtime / "runtime.exe";
#else
    const auto executable = runtime / "runtime";
#endif
    if (!std::filesystem::is_regular_file(executable, error) ||
        !std::filesystem::is_regular_file(runtime / "assets/shaders/PresentVS.glsl", error) ||
        !std::filesystem::is_regular_file(runtime / "ScriptCore.dll", error) || error)
        return fail("Runtime 模板不完整");
    FileAssetManager validation;
    if (!validation.RegisterAssets(assets) || !validation.IsAssetValid(project.GetStartScene()) ||
        validation.GetAssetMetadata(project.GetStartScene())->type != AssetType::Scene ||
        !validation.LoadAsset(project.GetStartScene())) return fail("请先设置有效的启动场景，并修复其资产依赖");
    if (!project.GetScriptAssembly().empty() &&
        (!std::filesystem::is_regular_file(project.GetScriptAssembly(), error) ||
         !std::filesystem::is_regular_file(runtime / "lib/mono/4.5/mscorlib.dll", error) || error))
        return fail("脚本程序集或模板中的 Mono 标准库缺失");

    const Path staging = output.parent_path() / (".zafkiel-export-" + std::to_string(static_cast<uint64>(UUID{})));
    if (!std::filesystem::create_directory(staging, error) || error) return fail("无法创建导出暂存目录");
    bool success = CopyTree(runtime, staging, message) && CopyTree(assets, staging / "game/assets", message);
    auto config = project.GetConfig();
    config.assetDirectory = "game/assets";
    config.libraryDirectory = "game/library";
    config.graphicsAPI = api == GraphicsAPI::OpenGL ? "OpenGL" : "Vulkan";
    if (success && !project.GetScriptAssembly().empty())
    {
        config.scriptAssembly = "game/library/AppAssembly.dll";
        std::filesystem::create_directories(staging / "game/library", error);
        if (!error) std::filesystem::copy_file(project.GetScriptAssembly(), staging / config.scriptAssembly, error);
        success = !error;
        if (!success) message = "复制游戏脚本程序集失败：" + error.message();
    }
    if (success) success = Project(config, staging / "project.yaml").Save();
    // 所有文件准备好以后才发布，失败只清理本次具体的暂存目录。
    if (success && existed) success = std::filesystem::remove(output, error);
    if (success) { std::filesystem::rename(staging, output, error); success = !error; }
    if (!success)
    {
        if (message.empty()) message = error ? error.message() : "写入发布配置失败";
        std::filesystem::remove_all(staging, error);
        if (error) Log::Error("Cannot clean incomplete export '{}': {}", staging.string(), error.message());
        return fail(message);
    }
    message = "导出成功：" + output.string();
    Log::Info("{}", message);
    return true;
}
}
