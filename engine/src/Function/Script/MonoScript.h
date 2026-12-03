#pragma once
#include "Function/Script/ScriptLanguage.h"
#include <mono/jit/jit.h>
#include <mono/metadata/image.h>
#include "Platform/Filesystem/Filesystem.h"
#include <mono/metadata/object-forward.h>
#include <mono/metadata/appdomain.h>
#include <unordered_map>

namespace Zafkiel
{

class MonoScript;
class MonoScriptInstance;
class MonoScriptDomain;

using MonoScriptMap = std::unordered_map<std::string, Ref<MonoScript>>;

class MonoDomainScope
{
  public:
    explicit MonoDomainScope(MonoDomain *domain) : previous(mono_domain_get())
    {
        if (domain != previous && !mono_domain_set(domain, false))
            Log::Fatal("Failed to enter Mono script domain");
    }
    ~MonoDomainScope() { if (previous && previous != mono_domain_get()) mono_domain_set(previous, false); }
    MonoDomainScope(const MonoDomainScope &) = delete;
    MonoDomainScope &operator=(const MonoDomainScope &) = delete;
  private:
    MonoDomain *previous;
};

class MonoScriptDomain : public ScriptContext
{
  public:
    MonoScriptDomain(const std::string &name, bool debugSymbols = false);
    ~MonoScriptDomain();
    bool LoadCoreAssembly(const Path &path) override;
    bool LoadAppAssembly(const Path &path) override;
    Ref<Script> FindScript(const std::string &name) const override;
    Ref<ScriptInstance> InstantiateScript(const Ref<MonoScript> &script, UUID uuid);
    MonoDomain *GetHandle() const { return handle; }
    MonoAssembly *GetCoreAssembly() const { return coreAssembly; }
    MonoImage *GetCoreAssemblyImage() const { return coreAssemblyImage; }
    MonoAssembly *GetAppAssembly() const { return appAssembly; }
    MonoImage *GetAppAssemblyImage() const { return appAssemblyImage; }
    MonoScriptMap &GetScripts() { return scripts; }
    const MonoScriptMap &GetScripts() const { return scripts; }
  private:
    Ref<MonoScript> RegisterCoreClass(const std::string &namespaceStr, const std::string &nameStr);
    void RegisterAppClass(MonoClass *monoClass);
    void LoadDebugSymbols(const Path &path, MonoImage *image);
    MonoDomain *handle = nullptr;
    std::string name;
    bool debugSymbols;
    MonoAssembly *coreAssembly = nullptr;
    MonoImage *coreAssemblyImage = nullptr;
    MonoAssembly *appAssembly = nullptr;
    MonoImage *appAssemblyImage = nullptr;
    Ref<MonoScript> scriptBaseClass;
    MonoScriptMap scripts;
};

struct MonoScriptField
{
    ScriptFieldInfo info;
    MonoClassField *handle = nullptr;
};

struct ScriptMethod
{
    MonoMethod *handle;
    bool isStatic;
};

class MonoScript : public Script
{
  public:
    friend class MonoScriptInstance;
    friend class MonoScriptDomain;

    MonoObject *Instantiate() const;
    MonoScriptField GetField(const std::string &name) const;
    ScriptMethod GetMethod(const std::string &name) const;
    ScriptMethod GetMethod(const std::string &name, int parameterCount) const;
    MonoObject *InvokeStaticMethod(const std::string &name, void **params) const;
    const std::unordered_map<std::string, MonoScriptField> &GetMonoFields() const { return fields; }
    std::unordered_map<std::string, ScriptMethod> GetMethods() const { return methods; }
    MonoClass *GetHandle() const { return monoClass; }
    const std::string &GetName() const override { return fullName; }
    Ref<ScriptInstance> CreateInstance(UUID entityUUID) override;
  private:
    template <typename T, typename... Args>
    friend Ref<T> CreateRef(Args &&...args);

    MonoScript(MonoScriptDomain *domain, MonoClass *monoClass, const std::string &classNamespace, const std::string &className);
    WeakRef<MonoScriptDomain> domain;
    std::string fullName;
    std::string classNamespace;
    std::string className;
    std::unordered_map<std::string, MonoScriptField> fields;
    std::vector<std::string> fieldOrder;
    std::unordered_map<std::string, ScriptMethod> methods;
    MonoClass *monoClass = nullptr;
};

class MonoScriptInstance final : public ScriptInstance
{
  public:
    MonoScriptInstance(MonoObject *instance, const Ref<MonoScript> &script);
    ~MonoScriptInstance() override;
    MonoObject *InvokeMethod(const std::string &name, void **params);
    MonoObject *InvokeMethod(ScriptMethod method, void **params);
    void OnCreate() override;
    void OnUpdate(float timestep) override;
    void OnDestroy() override;

    std::vector<ScriptFieldInfo> GetFields() const override;
    ScriptValue GetFieldValue(const std::string &name) const override;
    bool SetFieldValue(const std::string &name, const ScriptValue &value) override;
    Ref<MonoScript> GetScript() const { return script; }

    MonoObject *GetHandle() const;

  private:
    // An externally retained instance must keep its context alive too.
    Ref<MonoScriptDomain> domain;
    Ref<MonoScript> script;
    uint32 gcHandle = 0;
};

}
