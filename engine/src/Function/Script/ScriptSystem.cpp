#include "Function/Script/ScriptSystem.h"

namespace Zafkiel
{
namespace
{
void WriteScriptValue(const ScriptValue &value, ISerializer &out)
{
    std::visit([&](const auto &item) {
        using T = std::decay_t<decltype(item)>;
        if constexpr (std::is_same_v<T, std::monostate>)
            // 序列化接口目前没有 Null，显式标记空引用，不与空字符串、空数组混淆。
            out.BeginMap().Key("$null").Value(true).EndMap();
        else if constexpr (std::is_same_v<T, std::vector<ScriptValue>>)
        {
            out.BeginSeq();
            for (const auto &element : item) WriteScriptValue(element, out);
            out.EndSeq();
        }
        else if constexpr (std::is_same_v<T, ScriptEntityReference>) out.Value(item.uuid);
        else if constexpr (std::is_same_v<T, ScriptEnumValue>) out.Value(item.value);
        else if constexpr (std::is_same_v<T, char16_t>) out.Value(static_cast<uint16>(item));
        else out.Value(item);
    }, value);
}

ScriptValue ReadScriptValue(ScriptFieldType type, ScriptFieldType elementType, const IDeserializer &data)
{
    if (data.IsMap() && data["$null"] && data["$null"].As<bool>()) return {};
    switch (type)
    {
        using enum ScriptFieldType;
    case Bool: return data.As<bool>();
    case Char: return static_cast<char16_t>(data.As<uint16>());
    case Int8: return data.As<int8_t>();
    case Int16: return data.As<int16_t>();
    case Int32: return data.As<int32_t>();
    case Int64: return data.As<int64_t>();
    case UInt8: return data.As<uint8>();
    case UInt16: return data.As<uint16>();
    case UInt32: return data.As<uint32>();
    case UInt64: return data.As<uint64>();
    case Float: return data.As<float>();
    case Double: return data.As<double>();
    case String: return data.As<std::string>();
    case Vector2: return data.As<vec2>();
    case Vector3: return data.As<vec3>();
    case Vector4: return data.As<vec4>();
    case Quaternion: return data.As<quat>();
    case Entity: return ScriptEntityReference{data.As<UUID>()};
    case Enum: return ScriptEnumValue{data.As<uint64>(), {}};
    case Array:
    {
        std::vector<ScriptValue> values;
        for (const auto &element : data.SeqElems()) values.push_back(ReadScriptValue(elementType, Unknown, element));
        return values;
    }
    default: return {};
    }
}
}

bool ScriptSystem::HasScript(UUID entityUUID, const std::string &className) const
{
    auto entityIt = entityScripts.find(entityUUID);
    if (entityIt == entityScripts.end())
        return false;

    return std::ranges::any_of(entityIt->second, [&](const ScriptRecord &script) {
        return script.className == className;
    });
}

Ref<ScriptInstance> ScriptSystem::GetScript(UUID entityUUID, const std::string &className) const
{
    auto entityIt = entityScripts.find(entityUUID);
    if (entityIt != entityScripts.end())
    {
        auto scriptIt = std::ranges::find(entityIt->second, className, &ScriptRecord::className);
        if (scriptIt != entityIt->second.end())
            return scriptIt->instance;
    }
    Log::Error("Entity script doesn't exist: {} {}", static_cast<uint64_t>(entityUUID), className);
    return nullptr;
}

Ref<ScriptInstance> ScriptSystem::AddScript(Entity entity, const std::string &className)
{
    UUID entityUUID = entity.GetUUID();
    if (HasScript(entityUUID, className))
        return GetScript(entityUUID, className);

    if (!context)
    {
        Log::Error("Cannot add script without a ScriptContext: {}", className);
        return nullptr;
    }

    Ref<Script> script = context->FindScript(className);
    if (!script)
    {
        Log::Error("Cannot find script: {}", className);
        return nullptr;
    }

    Ref<ScriptInstance> instance = script->CreateInstance(entityUUID);
    if (!instance)
        return nullptr;

    auto [entityIt, inserted] = entityScripts.try_emplace(entityUUID);
    if (inserted)
        entityOrder.push_back(entityUUID);
    entityIt->second.push_back({className, instance});
    if (running)
        instance->OnCreate();
    return instance;
}

void ScriptSystem::RemoveScript(UUID entityUUID, const std::string &className)
{
    auto entityIt = entityScripts.find(entityUUID);
    if (entityIt == entityScripts.end())
        return;

    auto scriptIt = std::ranges::find(entityIt->second, className, &ScriptRecord::className);
    if (scriptIt == entityIt->second.end())
        return;

    if (running && scriptIt->instance)
        scriptIt->instance->OnDestroy();
    entityIt->second.erase(scriptIt);
    if (entityIt->second.empty())
    {
        entityScripts.erase(entityIt);
        std::erase(entityOrder, entityUUID);
    }
}

void ScriptSystem::RemoveScripts(UUID entityUUID)
{
    auto entityIt = entityScripts.find(entityUUID);
    if (entityIt == entityScripts.end())
        return;

    if (running)
        for (const ScriptRecord &script : entityIt->second)
            if (script.instance)
                script.instance->OnDestroy();
    entityScripts.erase(entityIt);
    std::erase(entityOrder, entityUUID);
}

const std::vector<ScriptRecord> &ScriptSystem::GetScripts(UUID entityUUID) const
{
    auto it = entityScripts.find(entityUUID);
    if (it != entityScripts.end())
        return it->second;
    static const std::vector<ScriptRecord> empty;
    return empty;
}

void ScriptSystem::OnStart()
{
    running = true;
    for (UUID entityUUID : entityOrder)
        for (ScriptRecord &script : entityScripts.at(entityUUID))
            script.instance->OnCreate();
}

void ScriptSystem::OnUpdate(float timestep)
{
    for (UUID entityUUID : entityOrder)
        for (ScriptRecord &script : entityScripts.at(entityUUID))
            script.instance->OnUpdate(timestep);
}

void ScriptSystem::OnStop()
{
    if (!running)
        return;
    for (UUID entityUUID : entityOrder)
        for (ScriptRecord &script : entityScripts.at(entityUUID))
            script.instance->OnDestroy();
    running = false;
}

void ScriptSystem::SerializeEntity(UUID entityUUID, ISerializer &out) const
{
    const auto &scripts = GetScripts(entityUUID);
    out.BeginMap();
    for (const ScriptRecord &script : scripts)
    {
        out.Key(script.className).BeginMap();
        for (const ScriptFieldInfo &field : script.instance->GetFields())
        {
            if (!field.IsSerializable())
                continue;
            ScriptValue fieldValue = script.instance->GetFieldValue(field.name);
            out.Key(field.name);
            WriteScriptValue(fieldValue, out);
        }
        out.EndMap();
    }
    out.EndMap();
}

void ScriptSystem::DeserializeEntity(Entity entity, const IDeserializer &data)
{
    for (auto &[scriptNameNode, fieldsNode] : data.MapItems())
    {
        std::string scriptName = scriptNameNode.As<std::string>();
        Ref<ScriptInstance> instance = AddScript(entity, scriptName);
        if (!instance)
            continue;

        for (const ScriptFieldInfo &field : instance->GetFields())
        {
            if (!field.IsSerializable() || !fieldsNode[field.name])
                continue;
            const IDeserializer &fieldNode = fieldsNode[field.name];
            if (!instance->SetFieldValue(field.name, ReadScriptValue(field.type, field.elementType, fieldNode)))
                Log::Error("Cannot restore script field {}.{}", scriptName, field.name);
        }
    }
}

void ScriptSystem::Clear()
{
    entityScripts.clear();
    entityOrder.clear();
    running = false;
}

}
