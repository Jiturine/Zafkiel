#pragma once

#include "Core/Base/UUID.h"
#include "Platform/Filesystem/Filesystem.h"

#include <string>
#include <variant>
#include <vector>

namespace Zafkiel
{

enum class ScriptFieldType
{
    Unknown,
    Bool, Char,
    Int8, Int16, Int32, Int64,
    UInt8, UInt16, UInt32, UInt64,
    Float, Double,
    String, Vector2, Vector3, Vector4, Quaternion,
    Enum, Entity, Array
};

struct ScriptEntityReference
{
    UUID uuid{0}; // 0 表示空引用，绝不保存托管对象地址。
    bool operator==(const ScriptEntityReference &) const = default;
};

struct ScriptEnumValue
{
    uint64 value = 0; // 保留底层整数的位模式，包含 ulong 枚举和负数枚举。
    std::string name;
    bool operator==(const ScriptEnumValue &) const = default;
};

// 数组递归使用相同的值类型；不把托管对象指针或 Mono 类型带到 UI 层。
struct ScriptValue : std::variant<std::monostate, bool, char16_t,
    int8_t, int16_t, int32_t, int64_t, uint8, uint16_t, uint32, uint64_t,
    float, double, std::string, vec2, vec3, vec4, quat,
    ScriptEntityReference, ScriptEnumValue, std::vector<ScriptValue>>
{
    using variant::variant;
    using variant::operator=;
};

enum class ScriptFieldAccess { Public, Private, Protected, Internal, ProtectedInternal, PrivateProtected };

struct ScriptEnumItem
{
    std::string name;
    uint64 value = 0;
};

struct ScriptFieldInfo
{
    std::string name;
    ScriptFieldType type = ScriptFieldType::Unknown;
    std::string typeName;
    ScriptFieldType elementType = ScriptFieldType::Unknown;
    std::vector<ScriptEnumItem> enumItems;
    ScriptFieldAccess access = ScriptFieldAccess::Public;
    bool isStatic = false;
    bool isReadOnly = false;
    bool isConst = false;
    bool isNotSerialized = false;

    bool IsVisible() const { return access == ScriptFieldAccess::Public && !isStatic; }
    // 展示规则与保存规则分开；延续原有实例字段保存行为，不因字段是 private 就丢失旧数据。
    bool IsSerializable() const { return !isStatic && !isReadOnly && !isConst && !isNotSerialized && type != ScriptFieldType::Unknown; }
};

class ScriptInstance : public RefCounted
{
  public:
    virtual ~ScriptInstance() = default;

    virtual void OnCreate() = 0;
    virtual void OnUpdate(float timestep) = 0;
    virtual void OnDestroy() = 0;

    virtual std::vector<ScriptFieldInfo> GetFields() const = 0;
    virtual ScriptValue GetFieldValue(const std::string &name) const = 0;
    virtual bool SetFieldValue(const std::string &name, const ScriptValue &value) = 0;
};

class Script : public RefCounted
{
  public:
    virtual ~Script() = default;

    virtual const std::string &GetName() const = 0;
    virtual Ref<ScriptInstance> CreateInstance(UUID entityUUID) = 0;
};

struct ScriptContextDesc
{
    std::string name;
    bool debugSymbols = false;
};

class ScriptContext : public RefCounted
{
  public:
    virtual ~ScriptContext() = default;
    virtual bool LoadCoreAssembly(const Path &path) = 0;
    virtual bool LoadAppAssembly(const Path &path) = 0;
    virtual Ref<Script> FindScript(const std::string &name) const = 0;
    bool HasScript(const std::string &name) const { return FindScript(name) != nullptr; }
};

class ScriptLanguage
{
  public:
    virtual ~ScriptLanguage() = default;

    virtual std::string_view GetName() const = 0;
    virtual Ref<ScriptContext> CreateContext(const ScriptContextDesc &desc) = 0;
};

}
