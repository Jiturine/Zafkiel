#include "Function/RHI/Backends/Vulkan/VulkanShader.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Core/Base/Crc.h"

namespace Zafkiel
{

vk::ShaderStageFlagBits ShaderTypeToVulkanType(ShaderType type)
{
    switch (type)
    {
        using enum ShaderType;
    case Vertex: return vk::ShaderStageFlagBits::eVertex;
    case Fragment: return vk::ShaderStageFlagBits::eFragment;
    case Geometry: return vk::ShaderStageFlagBits::eGeometry;
    case Compute: return vk::ShaderStageFlagBits::eCompute;
    default: { Log::Error("Unsupported Vulkan shader stage"); return vk::ShaderStageFlagBits::eAll; }
    }
}

vk::Format ShaderDataTypeToVulkanFormat(ShaderFundamentalType type)
{
    switch (type)
    {
        using enum ShaderReflection::FundamentalKind;
    case Float: return vk::Format::eR32Sfloat;
    case Float2:
        return vk::Format::eR32G32Sfloat;
    case Float3:
        return vk::Format::eR32G32B32Sfloat;
    case Float4:
        return vk::Format::eR32G32B32A32Sfloat;
    case Int:
        return vk::Format::eR32Sint;
    case Int2: return vk::Format::eR32G32Sint;
    case Int3: return vk::Format::eR32G32B32Sint;
    case Int4: return vk::Format::eR32G32B32A32Sint;
    case UInt:
        return vk::Format::eR32Uint;
    case UInt2: return vk::Format::eR32G32Uint;
    case UInt3: return vk::Format::eR32G32B32Uint;
    case UInt4: return vk::Format::eR32G32B32A32Uint;
    default: { Log::Error("Unsupported Vulkan vertex attribute format"); return vk::Format::eUndefined; }
    }
}

const ShaderReflection::Fundamental *SPIRTypeToShaderDataType(const spirv_cross::SPIRType &type)
{
    switch (type.basetype)
    {
        using enum spirv_cross::SPIRType::BaseType;
    case Float:
        if (type.columns == 1)
        {
            if (type.vecsize == 1) return ShaderReflection::GetFundamentalType(ShaderReflection::FundamentalKind::Float);
            if (type.vecsize == 2) return ShaderReflection::GetFundamentalType(ShaderReflection::FundamentalKind::Float2);
            if (type.vecsize == 3) return ShaderReflection::GetFundamentalType(ShaderReflection::FundamentalKind::Float3);
            if (type.vecsize == 4) return ShaderReflection::GetFundamentalType(ShaderReflection::FundamentalKind::Float4);
        }
        if (type.columns == 3 && type.vecsize == 3)
            return ShaderReflection::GetFundamentalType(ShaderReflection::FundamentalKind::Mat3);
        if (type.columns == 4 && type.vecsize == 4)
            return ShaderReflection::GetFundamentalType(ShaderReflection::FundamentalKind::Mat4);
        break;
    case UInt:
        if (type.columns == 1)
        {
            using enum ShaderReflection::FundamentalKind;
            if (type.vecsize == 1) return ShaderReflection::GetFundamentalType(UInt);
            if (type.vecsize == 2) return ShaderReflection::GetFundamentalType(UInt2);
            if (type.vecsize == 3) return ShaderReflection::GetFundamentalType(UInt3);
            if (type.vecsize == 4) return ShaderReflection::GetFundamentalType(UInt4);
        }
        break;
    case Int:
        if (type.columns == 1)
        {
            using enum ShaderReflection::FundamentalKind;
            if (type.vecsize == 1) return ShaderReflection::GetFundamentalType(Int);
            if (type.vecsize == 2) return ShaderReflection::GetFundamentalType(Int2);
            if (type.vecsize == 3) return ShaderReflection::GetFundamentalType(Int3);
            if (type.vecsize == 4) return ShaderReflection::GetFundamentalType(Int4);
        }
        break;
    default: break;
    }
    { Log::Error("Unsupported SPIR-V shader data type"); return nullptr; }
}

const uint32 ShaderDataTypeSize(ShaderFundamentalType type)
{
    const uint32 size = GetSizeOfShaderFundamentalType(type);
    if (size == 0) Log::Fatal("Invalid vertex input type");
    return size;
}

void VulkanShaderRegistry::RemoveShader(VulkanShader *shader)
{
    const auto [first, last] = shaderMap.equal_range(shader->GetShaderKey());
    for (auto it = first; it != last; ++it)
    {
        if (it->second == shader)
        {
            shaderMap.erase(it);
            return;
        }
    }
}

VulkanShader::VulkanShader(Buffer code, VulkanDevice &device, ShaderResourceTable &shaderResourceTable,
                           ShaderKey shaderKey, uint64 shaderId)
    : shaderModule(nullptr), device(device), shaderKey(shaderKey), shaderId(shaderId),
      codeBytes(code.Data<uint8>(), code.Data<uint8>() + code.Size<uint8>()), SRT(shaderResourceTable)
{
    vk::ShaderModuleCreateInfo createInfo;
    createInfo.setCode({code.Size<uint32_t>(), code.Data<uint32_t>()});
    shaderModule = device.GetHandle().createShaderModule(createInfo);
}

VulkanShader::~VulkanShader()
{
    device.GetShaderRegistry().RemoveShader(this);
}

bool VulkanShader::MatchesCode(Buffer code) const
{
    return code.Size<uint8>() == codeBytes.size() &&
           std::equal(codeBytes.begin(), codeBytes.end(), code.Data<uint8>());
}

VulkanVertexShader::VulkanVertexShader(Buffer code, VulkanDevice &device,
                                       Scope<ShaderReflection::SpirvReflection> spvReflection,
                                       ShaderKey shaderKey, uint64 shaderId)
    : RHIVertexShader(spvReflection->GetShaderResourceTable()), 
      VulkanShader(code, device, *shaderResourceTable.get(), shaderKey, shaderId)
{
    spirv_cross::Compiler compiler(code.Data<uint32>(), code.Size<uint32>());
    spirv_cross::ShaderResources resources = compiler.get_shader_resources();

    auto inputs = resources.stage_inputs;
    std::ranges::sort(inputs, {}, [&](const auto &input)
    {
        return compiler.get_decoration(input.id, spv::DecorationLocation);
    });
    uint32 offset = 0;
    for (const auto &input : inputs)
    {
        auto &type = compiler.get_type(input.type_id);
        auto dataType = SPIRTypeToShaderDataType(type)->GetKind();
        ShaderVertexInput::InputLayout elementLayout
        {
            .name = compiler.get_name(input.id),
            .location = compiler.get_decoration(input.id, spv::DecorationLocation),
            .size = ShaderDataTypeSize(dataType),
            .offset = offset,
            .type = dataType
        };
        vertexInput.inputs.push_back(elementLayout);
        offset += elementLayout.size;
    }
    vertexInput.stride = offset;
}

}
