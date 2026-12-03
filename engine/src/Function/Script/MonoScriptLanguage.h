#pragma once
#include "Function/Script/MonoScript.h"

namespace Zafkiel
{
class MonoScriptLanguage final : public ScriptLanguage
{
  public:
    explicit MonoScriptLanguage(bool enableDebugger = false, Path runtimeDirectory = {});
    ~MonoScriptLanguage() override;
    MonoScriptLanguage(const MonoScriptLanguage &) = delete;
    MonoScriptLanguage &operator=(const MonoScriptLanguage &) = delete;

    static void Init(bool enableDebugger = false, Path runtimeDirectory = {}) { instance = new MonoScriptLanguage(enableDebugger, MoveTemp(runtimeDirectory)); }
    static void Destroy() { delete instance; instance = nullptr; }
    static MonoScriptLanguage &Instance() { return *instance; }

    std::string_view GetName() const override { return "CSharp"; }
    Ref<ScriptContext> CreateContext(const ScriptContextDesc &desc) override;

  private:
    inline static MonoScriptLanguage *instance = nullptr;
    MonoDomain *rootDomain = nullptr;
};
}
