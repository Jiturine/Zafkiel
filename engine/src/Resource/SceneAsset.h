#pragma once

#include "Function/Scene/Scene.h"
#include "Resource/Asset.h"

namespace Zafkiel 
{
class SceneAsset : public Asset 
{
  public:
    virtual AssetType GetAssetType() const override { return AssetType::Scene; }

    SceneAsset(AssetHandle handle, const std::string &sceneData)
        : Asset(handle), sceneData(sceneData)
    {
    }
    
    Scope<Scene> LoadScene(const Ref<ScriptContext> &scriptContext = {})
    {
        // 没有对应脚本类型时拒绝加载，避免记录被静默丢弃后再保存覆盖。
        const YamlDeserializer data(sceneData);
        for (const auto &[entity, record] : data.MapItems())
        {
            const auto &scripts = record["Scripts"];
            if (!scripts) continue;
            if (!scripts.IsMap()) return nullptr;
            for (const auto &[name, fields] : scripts.MapItems())
            {
                const auto className = name.As<std::string>();
                if (!scriptContext || !scriptContext->HasScript(className))
                {
                    Log::Error("Scene {} requires unavailable script '{}'", static_cast<uint64>(handle), className);
                    return nullptr;
                }
            }
        }
        return CreateScope<Scene>(sceneData, scriptContext);
    }

  private:
    std::string sceneData;
};  
}
