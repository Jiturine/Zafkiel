#include "Function/Script/MonoScriptValue.h"
#include <mono/metadata/attrdefs.h>
#include <mono/metadata/appdomain.h>
#include <mono/metadata/class.h>
#include <mono/metadata/mono-gc.h>
#include <unicode/unistr.h>
#include <cstring>

namespace Zafkiel
{
namespace
{
// 对数组内元素装箱、构造字符串时可能发生 GC；在此次转换期间固定对象。
class MonoValueRoot
{
  public:
    explicit MonoValueRoot(MonoObject *object) : handle(object ? mono_gchandle_new(object, true) : 0) {}
    ~MonoValueRoot() { if (handle) mono_gchandle_free(handle); }
    MonoObject *Get() const { return handle ? mono_gchandle_get_target(handle) : nullptr; }
    MonoValueRoot(const MonoValueRoot &) = delete;
  private:
    uint32 handle;
};

std::string TypeName(MonoType *type)
{
    char *name = mono_type_get_name(type);
    std::string result = name ? name : "";
    mono_free(name);
    return result;
}

ScriptFieldType FieldType(MonoType *type, uint32 depth = 0)
{
    using enum ScriptFieldType;
    if (!type || mono_type_is_byref(type) || depth > 16) return Unknown;
    switch (mono_type_get_type(type))
    {
    case MONO_TYPE_BOOLEAN: return Bool;
    case MONO_TYPE_CHAR: return Char;
    case MONO_TYPE_I1: return Int8;
    case MONO_TYPE_I2: return Int16;
    case MONO_TYPE_I4: return Int32;
    case MONO_TYPE_I8: return Int64;
    case MONO_TYPE_U1: return UInt8;
    case MONO_TYPE_U2: return UInt16;
    case MONO_TYPE_U4: return UInt32;
    case MONO_TYPE_U8: return UInt64;
    case MONO_TYPE_R4: return Float;
    case MONO_TYPE_R8: return Double;
    case MONO_TYPE_STRING: return String;
    case MONO_TYPE_SZARRAY:
    {
        const auto element = FieldType(mono_class_get_type(mono_class_get_element_class(mono_class_from_mono_type(type))), depth + 1);
        // 本轮先支持一维同类型数组，不把任意托管对象图带入场景文件。
        return element != Unknown && element != Array ? Array : Unknown;
    }
    default: break;
    }
    auto *klass = mono_class_from_mono_type(type);
    if (mono_class_is_enum(klass)) return Enum;
    const auto name = TypeName(type);
    if (name == "Zafkiel.Vector2") return Vector2;
    if (name == "Zafkiel.Vector3") return Vector3;
    if (name == "Zafkiel.Vector4") return Vector4;
    if (name == "Zafkiel.Quaternion") return Quaternion;
    if (name == "Zafkiel.Entity") return Entity;
    return Unknown;
}

template <typename T> T Unbox(MonoObject *object)
{
    T result{};
    std::memcpy(&result, mono_object_unbox(object), sizeof(T));
    return result;
}

uint64 EnumBits(MonoType *type, MonoObject *object)
{
    switch (mono_type_get_type(type))
    {
    case MONO_TYPE_I1: return static_cast<uint64>(Unbox<int8_t>(object));
    case MONO_TYPE_I2: return static_cast<uint64>(Unbox<int16_t>(object));
    case MONO_TYPE_I4: return static_cast<uint64>(Unbox<int32_t>(object));
    case MONO_TYPE_I8: return static_cast<uint64>(Unbox<int64_t>(object));
    case MONO_TYPE_U1: return Unbox<uint8>(object);
    case MONO_TYPE_U2: return Unbox<uint16>(object);
    case MONO_TYPE_U4: return Unbox<uint32>(object);
    case MONO_TYPE_U8: return Unbox<uint64>(object);
    default: return 0;
    }
}

std::vector<ScriptEnumItem> EnumItems(MonoClass *klass)
{
    std::vector<ScriptEnumItem> items;
    void *iterator = nullptr;
    while (auto *field = mono_class_get_fields(klass, &iterator))
        if (mono_field_get_flags(field) & MONO_FIELD_ATTR_LITERAL)
            if (auto *value = mono_field_get_value_object(mono_domain_get(), field, nullptr))
                items.push_back({mono_field_get_name(field), EnumBits(mono_class_enum_basetype(klass), value)});
    return items;
}

bool Encode(MonoType *type, const ScriptValue &value, MonoObject *&result, uint32 depth)
{
    if (depth > 16) return false;
    auto *klass = mono_class_from_mono_type(type);
    const auto kind = FieldType(type);
    result = nullptr;
    if (std::holds_alternative<std::monostate>(value))
        return kind == ScriptFieldType::String || kind == ScriptFieldType::Entity || kind == ScriptFieldType::Array;
    if (kind == ScriptFieldType::Array)
    {
        const auto *elements = std::get_if<std::vector<ScriptValue>>(&value);
        if (!elements) return false;
        auto *elementClass = mono_class_get_element_class(klass);
        auto *elementType = mono_class_get_type(elementClass);
        auto *array = mono_array_new(mono_domain_get(), elementClass, elements->size());
        if (!array) return false;
        MonoValueRoot root(reinterpret_cast<MonoObject *>(array));
        for (size_t i = 0; i < elements->size(); ++i)
        {
            MonoObject *element = nullptr;
            if (!Encode(elementType, (*elements)[i], element, depth + 1)) return false;
            MonoValueRoot elementRoot(element);
            if (mono_class_is_valuetype(elementClass))
                std::memcpy(mono_array_addr_with_size(array, mono_array_element_size(klass), i),
                    mono_object_unbox(element), mono_array_element_size(klass));
            else mono_array_setref(array, i, element);
        }
        result = root.Get();
        return true;
    }
    if (kind == ScriptFieldType::String)
    {
        const auto *text = std::get_if<std::string>(&value);
        if (!text) return false;
        result = reinterpret_cast<MonoObject *>(mono_string_new_len(mono_domain_get(), text->data(), text->size()));
        return result != nullptr;
    }
    if (kind == ScriptFieldType::Entity)
    {
        const auto *reference = std::get_if<ScriptEntityReference>(&value);
        if (!reference) return false;
        if (static_cast<uint64>(reference->uuid) == 0) return true;
        MonoValueRoot root(mono_object_new(mono_domain_get(), klass));
        auto *constructor = mono_class_get_method_from_name(klass, ".ctor", 1);
        if (!root.Get() || !constructor) return false;
        uint64 uuid = reference->uuid;
        void *arguments[] = {&uuid};
        MonoObject *exception = nullptr;
        mono_runtime_invoke(constructor, root.Get(), arguments, &exception);
        if (exception) return false;
        result = root.Get();
        return true;
    }
    if (kind == ScriptFieldType::Enum)
    {
        const auto *enumerator = std::get_if<ScriptEnumValue>(&value);
        if (!enumerator) return false;
        // 按真实底层类型写入，避免 byte/short 枚举越界或 ulong 枚举截断。
        const auto raw = enumerator->value;
        switch (mono_type_get_type(mono_class_enum_basetype(klass)))
        {
#define BOX_ENUM(code, T) case code: { T number = static_cast<T>(raw); if (static_cast<uint64>(number) != raw) return false; result = mono_value_box(mono_domain_get(), klass, &number); return result != nullptr; }
        BOX_ENUM(MONO_TYPE_I1, int8_t)
        BOX_ENUM(MONO_TYPE_I2, int16_t)
        BOX_ENUM(MONO_TYPE_I4, int32_t)
        BOX_ENUM(MONO_TYPE_I8, int64_t)
        BOX_ENUM(MONO_TYPE_U1, uint8)
        BOX_ENUM(MONO_TYPE_U2, uint16)
        BOX_ENUM(MONO_TYPE_U4, uint32)
        BOX_ENUM(MONO_TYPE_U8, uint64)
#undef BOX_ENUM
        default: return false;
        }
    }
    return std::visit([&](const auto &number) {
        using T = std::decay_t<decltype(number)>;
        bool matches = false;
        using enum ScriptFieldType;
        if constexpr (std::is_same_v<T, bool>) matches = kind == Bool;
        else if constexpr (std::is_same_v<T, char16_t>) matches = kind == Char;
        else if constexpr (std::is_same_v<T, int8_t>) matches = kind == Int8;
        else if constexpr (std::is_same_v<T, int16_t>) matches = kind == Int16;
        else if constexpr (std::is_same_v<T, int32_t>) matches = kind == Int32;
        else if constexpr (std::is_same_v<T, int64_t>) matches = kind == Int64;
        else if constexpr (std::is_same_v<T, uint8>) matches = kind == UInt8;
        else if constexpr (std::is_same_v<T, uint16>) matches = kind == UInt16;
        else if constexpr (std::is_same_v<T, uint32>) matches = kind == UInt32;
        else if constexpr (std::is_same_v<T, uint64>) matches = kind == UInt64;
        else if constexpr (std::is_same_v<T, float>) matches = kind == Float;
        else if constexpr (std::is_same_v<T, double>) matches = kind == Double;
        else if constexpr (std::is_same_v<T, vec2>) matches = kind == Vector2;
        else if constexpr (std::is_same_v<T, vec3>) matches = kind == Vector3;
        else if constexpr (std::is_same_v<T, vec4>) matches = kind == Vector4;
        else if constexpr (std::is_same_v<T, quat>) matches = kind == Quaternion;
        if (!matches) return false;
        result = mono_value_box(mono_domain_get(), klass, const_cast<T *>(&number));
        return result != nullptr;
    }, value);
}
}

ScriptFieldInfo DescribeMonoScriptField(MonoClassField *field)
{
    ScriptFieldInfo info;
    auto *type = mono_field_get_type(field);
    const auto flags = mono_field_get_flags(field);
    info.name = mono_field_get_name(field);
    info.type = FieldType(type);
    info.typeName = TypeName(type);
    info.isStatic = flags & MONO_FIELD_ATTR_STATIC;
    info.isReadOnly = flags & MONO_FIELD_ATTR_INIT_ONLY;
    info.isConst = flags & MONO_FIELD_ATTR_LITERAL;
    info.isNotSerialized = flags & MONO_FIELD_ATTR_NOT_SERIALIZED;
    switch (flags & MONO_FIELD_ATTR_FIELD_ACCESS_MASK)
    {
    case MONO_FIELD_ATTR_PUBLIC: info.access = ScriptFieldAccess::Public; break;
    case MONO_FIELD_ATTR_FAMILY: info.access = ScriptFieldAccess::Protected; break;
    case MONO_FIELD_ATTR_ASSEMBLY: info.access = ScriptFieldAccess::Internal; break;
    case MONO_FIELD_ATTR_FAM_OR_ASSEM: info.access = ScriptFieldAccess::ProtectedInternal; break;
    case MONO_FIELD_ATTR_FAM_AND_ASSEM: info.access = ScriptFieldAccess::PrivateProtected; break;
    default: info.access = ScriptFieldAccess::Private; break;
    }
    auto *klass = mono_class_from_mono_type(type);
    if (info.type == ScriptFieldType::Array)
    {
        klass = mono_class_get_element_class(klass);
        info.elementType = FieldType(mono_class_get_type(klass));
    }
    if (mono_class_is_enum(klass)) info.enumItems = EnumItems(klass);
    return info;
}

ScriptValue ReadMonoScriptValue(MonoType *type, MonoObject *object, uint32 depth)
{
    if (!object || depth > 16) return {};
    MonoValueRoot root(object);
    auto *klass = mono_class_from_mono_type(type);
    switch (FieldType(type))
    {
        using enum ScriptFieldType;
    case Bool: return Unbox<bool>(object);
    case Char: return Unbox<char16_t>(object);
    case Int8: return Unbox<int8_t>(object);
    case Int16: return Unbox<int16_t>(object);
    case Int32: return Unbox<int32_t>(object);
    case Int64: return Unbox<int64_t>(object);
    case UInt8: return Unbox<uint8>(object);
    case UInt16: return Unbox<uint16>(object);
    case UInt32: return Unbox<uint32>(object);
    case UInt64: return Unbox<uint64>(object);
    case Float: return Unbox<float>(object);
    case Double: return Unbox<double>(object);
    case Vector2: return Unbox<vec2>(object);
    case Vector3: return Unbox<vec3>(object);
    case Vector4: return Unbox<vec4>(object);
    case Quaternion: return Unbox<quat>(object);
    case String:
    {
        auto *text = reinterpret_cast<MonoString *>(object);
        std::string result;
        icu::UnicodeString(mono_string_chars(text), mono_string_length(text)).toUTF8String(result);
        return result;
    }
    case Entity:
    {
        uint64 uuid = 0;
        auto *field = mono_class_get_field_from_name(klass, "_uuid");
        if (!field) return {};
        mono_field_get_value(object, field, &uuid);
        return ScriptEntityReference{UUID{uuid}};
    }
    case Enum:
    {
        ScriptEnumValue result{EnumBits(mono_class_enum_basetype(klass), object), {}};
        for (const auto &item : EnumItems(klass))
            if (item.value == result.value) { result.name = item.name; break; }
        return result;
    }
    case Array:
    {
        auto *array = reinterpret_cast<MonoArray *>(object);
        auto *elementClass = mono_class_get_element_class(klass);
        auto *elementType = mono_class_get_type(elementClass);
        std::vector<ScriptValue> values;
        values.reserve(mono_array_length(array));
        for (size_t i = 0; i < mono_array_length(array); ++i)
        {
            auto *element = mono_class_is_valuetype(elementClass)
                ? mono_value_box(mono_domain_get(), elementClass, mono_array_addr_with_size(array, mono_array_element_size(klass), i))
                : mono_array_get(array, MonoObject *, i);
            values.push_back(ReadMonoScriptValue(elementType, element, depth + 1));
        }
        return values;
    }
    default: return {};
    }
}

bool WriteMonoScriptField(MonoObject *instance, MonoClassField *field, const ScriptValue &value)
{
    MonoValueRoot instanceRoot(instance);
    const auto flags = mono_field_get_flags(field);
    if (flags & (MONO_FIELD_ATTR_INIT_ONLY | MONO_FIELD_ATTR_LITERAL)) return false;
    MonoObject *object = nullptr;
    auto *type = mono_field_get_type(field);
    if (!Encode(type, value, object, 0)) return false;
    MonoValueRoot root(object);
    // 值类型传未装箱的数据地址，引用类型传对象本身；两者不能按同一种内存格式写入。
    void *data = mono_class_is_valuetype(mono_class_from_mono_type(type)) ? mono_object_unbox(object) : object;
    if (flags & MONO_FIELD_ATTR_STATIC)
        mono_field_static_set_value(mono_class_vtable(mono_domain_get(), mono_field_get_parent(field)), field, data);
    else mono_field_set_value(instanceRoot.Get(), field, data);
    return true;
}
}
