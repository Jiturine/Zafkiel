#include "Function/Script/MonoScript.h"
#include "Function/Script/MonoScriptValue.h"
#include "Function/Scene/Components.h"
#include "mono/metadata/appdomain.h"
#include "mono/metadata/attrdefs.h"
#include "mono/metadata/class.h"
#include "mono/metadata/mono-gc.h"
#include "Function/Script/ScriptGlue.h"
#include <cstring>
#include <mono/metadata/assembly.h>
#include <mono/metadata/loader.h>
#include <mono/metadata/tokentype.h>
#include <mono/metadata/object.h>
#include <mono/metadata/mono-debug.h>
#include "Platform/Filesystem/Filesystem.h"
#include "Function/Scene/Scene.h"

namespace Zafkiel
{
static std::string MonoStringToCppString(MonoString *string)
{
    char *cStr = mono_string_to_utf8(string);
    std::string res(cStr);
    mono_free(cStr);
    return res;
}

static void LogMonoException(MonoObject *exception, uint32 depth = 0)
{
    // 不调用异常的虚拟 ToString；它会再次执行托管代码，可能掩盖原始异常甚至二次崩溃。
    const auto root = mono_gchandle_new(exception, false);
    auto *type = mono_object_get_class(exception);
    MonoString *message = nullptr;
    for (auto *base = type; base; base = mono_class_get_parent(base))
        if (auto *field = mono_class_get_field_from_name(base, "_message"))
        {
            mono_field_get_value(mono_gchandle_get_target(root), field, &message);
            break;
        }
    Log::Error("Script exception {}.{}: {}", mono_class_get_namespace(type), mono_class_get_name(type),
        message ? MonoStringToCppString(message) : "(no message)");
    if (depth < 3)
        for (auto *base = type; base; base = mono_class_get_parent(base))
            if (auto *field = mono_class_get_field_from_name(base, "_innerException"))
            {
                MonoObject *inner = nullptr;
                mono_field_get_value(mono_gchandle_get_target(root), field, &inner);
                if (inner) LogMonoException(inner, depth + 1);
                break;
            }
    mono_gchandle_free(root);
}

Ref<ScriptInstance> MonoScriptDomain::InstantiateScript(const Ref<MonoScript> &script, UUID uuid)
{
    MonoDomainScope scope(handle);
    auto rawInstance = mono_object_new(handle, script->monoClass);
    if (!rawInstance)
    {
        Log::Error("Failed to instantiate script: {}", script->GetName());
        return nullptr;
    }
    mono_runtime_object_init(rawInstance);
    auto constructor = scriptBaseClass->GetMethod(".ctor", 1);
    auto instance = CreateRef<MonoScriptInstance>(rawInstance, script);
    void *params = &uuid;
    instance->InvokeMethod(constructor, &params);
    return instance;
}

MonoScriptDomain::MonoScriptDomain(const std::string &name, bool debugSymbols)
    : name(name), debugSymbols(debugSymbols)
{
    handle = mono_domain_create_appdomain(this->name.data(), nullptr);
    if (!handle)
    {
        Log::Error("Failed to Create Domain!");
        return;
    }
    if (debugSymbols) mono_debug_domain_create(handle);
}

MonoScriptDomain::~MonoScriptDomain()
{
    scripts.clear();
    coreAssembly = nullptr;
    coreAssemblyImage = nullptr;
    appAssembly = nullptr;
    appAssemblyImage = nullptr;
    scriptBaseClass = nullptr;
#ifndef NDEBUG
    // mono_domain_unload(handle);
#endif
    // mono_gc_collect(mono_gc_max_generation());
    handle = nullptr;
}

Ref<Script> MonoScriptDomain::FindScript(const std::string &name) const
{
    auto it = scripts.find(name);
    return it != scripts.end() ? Ref<Script>(it->second) : nullptr;
}
void MonoScriptDomain::LoadDebugSymbols(const Path &path, MonoImage *image)
{
    if (!debugSymbols) return;
    Path pdbPath = path;
    pdbPath.replace_extension(".pdb");
    if (std::filesystem::exists(pdbPath))
    {
        ScopedBuffer data = FileSystem::ReadBytes(pdbPath);
        mono_debug_open_image_from_memory(image, data.Data<uint8>(), data.Size<uint8>());
    }
}

bool MonoScriptDomain::LoadCoreAssembly(const Path &path)
{
    if (!handle) return false;
    MonoDomainScope scope(handle);
    coreAssembly = mono_domain_assembly_open(handle, path.string().c_str());
    if (!coreAssembly)
    {
        Log::Error("Failed to Load Core Assembly: {}", path.string());
        return false;
    }
    coreAssemblyImage = mono_assembly_get_image(coreAssembly);
    if (!coreAssemblyImage)
    {
        Log::Error("Failed to Load Core Assembly Image: {}", path.string());
        return false;
    }

    if (!mono_class_from_name(coreAssemblyImage, "Zafkiel", "Script"))
    {
        Log::Error("Core assembly has no Zafkiel.Script: {}", path.string());
        return false;
    }
    scriptBaseClass = RegisterCoreClass("Zafkiel", "Script");

    ScriptGlue::AddInternalCalls();
    LoadDebugSymbols(path, coreAssemblyImage);
    return true;
}

bool MonoScriptDomain::LoadAppAssembly(const Path &path)
{
    if (!handle || !scriptBaseClass)
    {
        Log::Error("Need to Load Core Assembly first!");
        return false;
    }
    MonoDomainScope scope(handle);
    appAssembly = mono_domain_assembly_open(handle, path.string().c_str());
    if (!appAssembly)
    {
        Log::Error("Failed to App Assembly: {}", path.string());
        return false;
    }
    appAssemblyImage = mono_assembly_get_image(appAssembly);
    if (!appAssemblyImage)
    {
        Log::Error("Failed to App Assembly Image: {}", path.string());
        return false;
    }

    scripts.clear();
    const MonoTableInfo *typeDefinitionsTable = mono_image_get_table_info(appAssemblyImage, MONO_TABLE_TYPEDEF);
    size_t numTypes = mono_table_info_get_rows(typeDefinitionsTable);

    for (size_t i = 0; i < numTypes; i++)
    {
        // 数组常量会生成嵌套辅助类型；不能用 namespace + 短名称重新查找这些 TypeDef。
        RegisterAppClass(mono_class_get(appAssemblyImage, MONO_TOKEN_TYPE_DEF | static_cast<uint32>(i + 1)));
    }
    LoadDebugSymbols(path, appAssemblyImage);
    return true;
}

Ref<MonoScript> MonoScriptDomain::RegisterCoreClass(const std::string &namespaceStr, const std::string &nameStr)
{
    auto monoClass = mono_class_from_name(coreAssemblyImage, namespaceStr.c_str(), nameStr.c_str());
    return CreateRef<MonoScript>(this, monoClass, namespaceStr, nameStr);
}

void MonoScriptDomain::RegisterAppClass(MonoClass *monoClass)
{
    if (!monoClass) return;
    bool isScript = mono_class_is_subclass_of(monoClass, scriptBaseClass->GetHandle(), false);
    if (isScript)
    {
        auto script = CreateRef<MonoScript>(this, monoClass, mono_class_get_namespace(monoClass), mono_class_get_name(monoClass));
        scripts[script->GetName()] = script;
    }
}

MonoObject *MonoScript::InvokeStaticMethod(const std::string &name, void **params) const
{
    auto context = domain.Lock();
    if (!context)
    {
        Log::Error("Script context has expired: {}", fullName);
        return nullptr;
    }
    MonoDomainScope scope(context->GetHandle());
    auto it = methods.find(name);
    if (it == methods.end())
    {
        Log::Error("Cannot Find Method: {}", name);
        return nullptr;
    }
    ScriptMethod method = it->second;
    if (!method.isStatic)
    {
        Log::Error("Method {} isn't Static!", name);
        return nullptr;
    }
    MonoObject *exc = nullptr;
    MonoObject *ret = mono_runtime_invoke(method.handle, nullptr, params, &exc);
    if (exc)
    {
        LogMonoException(exc);
        return nullptr;
    }
    return ret;
}

MonoScript::MonoScript(MonoScriptDomain *domain, MonoClass *monoClass, const std::string &classNamespace, const std::string &className)
    : domain(Ref<MonoScriptDomain>(domain)),
      fullName(!classNamespace.empty() ? std::format("{}.{}", classNamespace, className) : className),
      classNamespace(classNamespace), className(className), monoClass(monoClass)
{
    char *typeName = mono_type_get_name(mono_class_get_type(monoClass));
    fullName = typeName;
    mono_free(typeName);
    // 收集游戏脚本基类中的字段，但不暴露 Script 自身的 Entity 等基础设施字段。
    for (auto *owner = monoClass; owner; owner = mono_class_get_parent(owner))
    {
        if (std::string_view(mono_class_get_namespace(owner)) == "Zafkiel" &&
            std::string_view(mono_class_get_name(owner)) == "Script") break;
        void *iterator = nullptr;
        while (auto *field = mono_class_get_fields(owner, &iterator))
        {
            auto info = DescribeMonoScriptField(field);
            const auto name = info.name;
            if (fields.try_emplace(name, MonoScriptField{MoveTemp(info), field}).second) fieldOrder.push_back(name);
        }
    }
    void *iterator = nullptr;
    while (auto method = mono_class_get_methods(monoClass, &iterator))
    {
        std::string methodName = mono_method_get_name(method);
        uint32 flags;
        mono_method_get_flags(method, &flags);
        bool isStatic = flags & MONO_METHOD_ATTR_STATIC;
        methods[methodName] = ScriptMethod{method, isStatic};
    }
}

Ref<ScriptInstance> MonoScript::CreateInstance(UUID entityUUID)
{
    auto context = domain.Lock();
    if (!context)
    {
        Log::Error("Cannot instantiate script from expired context: {}", fullName);
        return nullptr;
    }
    return context->InstantiateScript(Ref<MonoScript>(this), entityUUID);
}

ScriptMethod MonoScript::GetMethod(const std::string &name) const
{
    auto it = methods.find(name);
    if (it == methods.end())
    {
        Log::Error("Cannot Find Script Method: {}", name);
        return ScriptMethod{};
    }
    return it->second;
}

ScriptMethod MonoScript::GetMethod(const std::string &name, int parameterCount) const
{
    MonoMethod *method = mono_class_get_method_from_name(monoClass, name.c_str(), parameterCount);
    if (!method)
    {
        Log::Error("Cannot Find Script Method: {} with {} parameters", name, parameterCount);
        return ScriptMethod{};
    }
    uint32 flags;
    mono_method_get_flags(method, &flags);
    return ScriptMethod{method, bool(flags & MONO_METHOD_ATTR_STATIC)};
}

MonoScriptField MonoScript::GetField(const std::string &name) const
{
    auto it = fields.find(name);
    if (it == fields.end())
    {
        Log::Error("Cannot Find Script Field: {}", name);
        return MonoScriptField{};
    }
    return it->second;
}

MonoObject *MonoScriptInstance::InvokeMethod(const std::string &name, void **params)
{
    MonoDomainScope scope(domain->GetHandle());
    auto it = script->methods.find(name);
    if (it == script->methods.end())
    {
        Log::Error("Cannot Find Method: {}", name);
        return nullptr;
    }
    ScriptMethod method = it->second;
    if (method.isStatic)
    {
        Log::Error("Method {} is Static!", name);
        return nullptr;
    }
    MonoObject *exc = nullptr;
    MonoObject *ret = mono_runtime_invoke(method.handle, GetHandle(), params, &exc);
    if (exc)
    {
        LogMonoException(exc);
        return nullptr;
    }
    return ret;
}

MonoObject *MonoScriptInstance::InvokeMethod(ScriptMethod method, void **params)
{
    MonoDomainScope scope(domain->GetHandle());
    if (!method.handle)
        return nullptr;

    if (method.isStatic)
    {
        Log::Error("Method is Static!");
        return nullptr;
    }
    MonoObject *exc = nullptr;
    MonoObject *ret = mono_runtime_invoke(method.handle, GetHandle(), params, &exc);
    if (exc)
    {
        LogMonoException(exc);
        return nullptr;
    }
    return ret;
}

void MonoScriptInstance::OnCreate()
{
    if (script->methods.contains("OnCreate"))
        InvokeMethod("OnCreate", nullptr);
}

void MonoScriptInstance::OnUpdate(float timestep)
{
    if (script->methods.contains("OnUpdate"))
    {
        void *param = &timestep;
        InvokeMethod("OnUpdate", &param);
    }
}

void MonoScriptInstance::OnDestroy()
{
    if (script->methods.contains("OnDestroy"))
        InvokeMethod("OnDestroy", nullptr);
}

MonoScriptInstance::MonoScriptInstance(MonoObject *instance, const Ref<MonoScript> &script)
    : domain(script->domain.Lock()), script(script), gcHandle(mono_gchandle_new(instance, false)) {}

MonoScriptInstance::~MonoScriptInstance()
{
    MonoDomainScope scope(domain->GetHandle());
    if (gcHandle)
        mono_gchandle_free(gcHandle);
}

MonoObject *MonoScriptInstance::GetHandle() const
{
    return gcHandle ? mono_gchandle_get_target(gcHandle) : nullptr;
}

std::vector<ScriptFieldInfo> MonoScriptInstance::GetFields() const
{
    std::vector<ScriptFieldInfo> result;
    result.reserve(script->fields.size());
    for (const auto &name : script->fieldOrder)
        result.push_back(script->fields.at(name).info);
    return result;
}

ScriptValue MonoScriptInstance::GetFieldValue(const std::string &name) const
{
    auto it = script->fields.find(name);
    if (it == script->fields.end())
        return {};

    if (it->second.info.type == ScriptFieldType::Unknown) return {};
    MonoDomainScope scope(domain->GetHandle());
    auto *field = it->second.handle;
    return ReadMonoScriptValue(mono_field_get_type(field),
        mono_field_get_value_object(domain->GetHandle(), field, GetHandle()));
}

bool MonoScriptInstance::SetFieldValue(const std::string &name, const ScriptValue &value)
{
    const auto field = script->fields.find(name);
    if (field == script->fields.end() || field->second.info.type == ScriptFieldType::Unknown) return false;
    MonoDomainScope scope(domain->GetHandle());
    return WriteMonoScriptField(GetHandle(), field->second.handle, value);
}
}
