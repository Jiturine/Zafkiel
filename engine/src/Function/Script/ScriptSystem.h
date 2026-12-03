#pragma once

#include "Core/Base/UUID.h"
#include "Core/Meta/Serializer/SerializerBase.h"
#include "Function/Scene/Entity.h"
#include "Function/Script/ScriptLanguage.h"

namespace Zafkiel
{

struct ScriptRecord
{
    std::string className;
    Ref<ScriptInstance> instance;
};

class ScriptSystem
{
  public:
    explicit ScriptSystem(const Ref<ScriptContext> &context = {}) : context(context) {}
    Ref<ScriptContext> GetContext() const { return context; }

    bool HasScript(UUID entityUUID, const std::string &className) const;
    Ref<ScriptInstance> GetScript(UUID entityUUID, const std::string &className) const;

    Ref<ScriptInstance> AddScript(Entity entity, const std::string &className);
    void RemoveScript(UUID entityUUID, const std::string &className);
    void RemoveScripts(UUID entityUUID);

    const std::vector<ScriptRecord> &GetScripts(UUID entityUUID) const;

    void OnStart();
    void OnUpdate(float timestep);
    void OnStop();

    void SerializeEntity(UUID entityUUID, ISerializer &out) const;
    void DeserializeEntity(Entity entity, const IDeserializer &data);

    void Clear();

  private:
    Ref<ScriptContext> context;
    std::unordered_map<UUID, std::vector<ScriptRecord>> entityScripts;
    std::vector<UUID> entityOrder;
    bool running = false;
};

}
