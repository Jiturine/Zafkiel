#pragma once

#include "Resource/Asset.h"
#include "Function/RHI/RHIResources.h"

namespace Zafkiel 
{

struct MaterialDesc 
{
    struct UniformBlockInfo
    {
        std::string name;
        const ShaderReflection::UniformBlock *type;
        std::unordered_map<std::string, std::string> paramMap;
        std::unordered_map<std::string, vec4> vec4Defaults;
    };
    std::vector<UniformBlockInfo> uniformBlocks;
    std::unordered_map<std::string, std::string> textureMap;
};

class Material : public RefCounted
{
  public:
    Material(AssetHandle materialAssetHandle, const MaterialDesc &desc);

    RHITexture *GetTexture(const std::string &name) const
    {
        auto found = textures.find(name);
        return found != textures.end() ? found->second.get() : nullptr;
    }

    RHIBuffer *GetUniformBuffer(const std::string &name) const
    {
        auto found = uniformBuffers.find(name);
        return found != uniformBuffers.end() ? found->second.get() : nullptr;
    }

  private:
    std::unordered_map<std::string, Ref<RHIBuffer>> uniformBuffers;
    std::unordered_map<std::string, Ref<RHITexture>> textures;
};

MaterialDesc CreatePBRMaterialDesc(const Ref<RHIFragmentShader> &fragmentShader);

}
