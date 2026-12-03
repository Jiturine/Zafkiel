#include "Function/Script/MonoScriptLanguage.h"
#include <mono/metadata/mono-debug.h>
#include <mono/metadata/assembly.h>
#include <mono/metadata/mono-config.h>

namespace Zafkiel
{
MonoScriptLanguage::MonoScriptLanguage(bool enableDebugger, Path runtimeDirectory)
{
#ifdef ZAFKIEL_MONO_DEFAULT_ROOT
    if (!std::filesystem::is_regular_file(runtimeDirectory / "lib/mono/4.5/mscorlib.dll"))
        runtimeDirectory = ZAFKIEL_MONO_DEFAULT_ROOT;
#endif
    if (!runtimeDirectory.empty())
    {
        const auto profile = runtimeDirectory / "lib/mono/4.5/mscorlib.dll";
        std::error_code error;
        if (std::filesystem::is_regular_file(profile, error))
            mono_set_dirs((runtimeDirectory / "lib").string().c_str(), (runtimeDirectory / "etc").string().c_str());
    }
    // 标准库的本机调用映射（如 System.IO）必须在创建根运行时之前加载。
    mono_config_parse(nullptr);
    // 调试符号可独立使用；只有宿主明确请求时才监听调试端口。
    if (enableDebugger)
    {
        std::vector<const char *> argv = {
            "--debugger-agent=transport=dt_socket,address=localhost:55555,server=y,suspend=n,loglevel=3,logfile=MonoDebugger.log",
            "--soft-breakpoints"};
        mono_jit_parse_options(argv.size(), (char **)argv.data());
    }
    mono_debug_init(MONO_DEBUG_FORMAT_MONO);
    rootDomain = mono_jit_init("ZafkielJITRuntime");
    if (!rootDomain) Log::Fatal("Failed to initialize Mono runtime");
    mono_domain_set(rootDomain, true);
}

MonoScriptLanguage::~MonoScriptLanguage()
{
    if (rootDomain) mono_domain_set(rootDomain, false);
    rootDomain = nullptr;
}

Ref<ScriptContext> MonoScriptLanguage::CreateContext(const ScriptContextDesc &desc)
{
    auto context = CreateRef<MonoScriptDomain>(desc.name, desc.debugSymbols);
    return context->GetHandle() ? Ref<ScriptContext>(context) : nullptr;
}
}
