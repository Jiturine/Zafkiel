#pragma once
#include "Function/RHI/RHIResources.h"
#include "Function/RHI/ShaderCompiler/SpirvReflection.h"
#include <vulkan/vulkan_raii.hpp>
#include <spirv_cross/spirv_cross.hpp>

namespace Zafkiel
{

class VulkanDevice;

vk::ShaderStageFlagBits ShaderTypeToVulkanType(ShaderType type);

const ShaderReflection::Fundamental *SPIRTypeToShaderDataType(const spirv_cross::SPIRType &type);

vk::Format ShaderDataTypeToVulkanFormat(ShaderFundamentalType type);

const uint32 ShaderDataTypeSize(ShaderFundamentalType type);

class VulkanShader
{
  public:
    VulkanShader(Buffer code, VulkanDevice &device, ShaderResourceTable &shaderResourceTable,
                 ShaderKey shaderKey, uint64 shaderId);

    virtual ~VulkanShader();

    vk::raii::ShaderModule &GetShaderModule() { return shaderModule; }

    ShaderResourceTable &GetShaderResourceTable() { return SRT; }

    ShaderKey GetShaderKey() const { return shaderKey; }
    uint64 GetShaderId() const { return shaderId; }
    bool MatchesCode(Buffer code) const;

  private:
    vk::raii::ShaderModule shaderModule;

    ShaderResourceTable &SRT;
  
    ShaderKey shaderKey;
    uint64 shaderId;
    std::vector<uint8> codeBytes;

    VulkanDevice &device;
};

class VulkanVertexShader : public RHIVertexShader, public VulkanShader
{
  public:
    VulkanVertexShader(Buffer code, VulkanDevice &device, Scope<ShaderReflection::SpirvReflection> spvReflection,
                       ShaderKey shaderKey, uint64 shaderId);
};

class VulkanFragmentShader : public RHIFragmentShader, public VulkanShader
{
  public:
    VulkanFragmentShader(Buffer code, VulkanDevice &device, Scope<ShaderReflection::SpirvReflection> spvReflection,
                         ShaderKey shaderKey, uint64 shaderId)
        : RHIFragmentShader(spvReflection->GetShaderResourceTable()), 
          VulkanShader(code, device, *shaderResourceTable.get(), shaderKey, shaderId) {}
};

class VulkanComputeShader : public RHIComputeShader, public VulkanShader
{
  public:
    VulkanComputeShader(Buffer code, VulkanDevice &device,
                        Scope<ShaderReflection::SpirvReflection> spvReflection,
                        ShaderKey shaderKey, uint64 shaderId)
        : RHIComputeShader(spvReflection->GetShaderResourceTable()),
          VulkanShader(code, device, *shaderResourceTable.get(), shaderKey, shaderId) {}
};

class VulkanShaderRegistry
{
  public:
    template <typename TShader>
    requires std::is_base_of_v<VulkanShader, TShader>
    Ref<TShader> CreateShader(Buffer code, VulkanDevice &device, Scope<ShaderReflection::SpirvReflection> spvReflection)
    {
        ShaderKey shaderKey = CalcShaderKey(code);
        
        if (auto shader = GetShader<TShader>(shaderKey, code))
        {
            return shader;
        }

        auto result = CreateRef<TShader>(
            code, device, MoveTemp(spvReflection), shaderKey, nextShaderId++);
        shaderMap.emplace(shaderKey, result.get());

        return result;
    }
    
    template <typename TShader>
    TShader *GetShader(ShaderKey shaderKey, Buffer code)
    {
        const auto [first, last] = shaderMap.equal_range(shaderKey);
        for (auto it = first; it != last; ++it)
        {
            if (auto *typed = dynamic_cast<TShader *>(it->second); typed && typed->MatchesCode(code))
                return typed;
        }
        return nullptr;
    }

    void RemoveShader(VulkanShader *shader);

  private:
    std::unordered_multimap<ShaderKey, VulkanShader *> shaderMap;
    uint64 nextShaderId = 1;
};

}
