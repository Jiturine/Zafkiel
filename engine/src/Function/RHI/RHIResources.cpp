#include "Function/RHI/RHIResources.h"
#include "Core/Base/Crc.h"

#include <charconv>

namespace Zafkiel
{
void ValidateSampledTextureBinding(const ShaderReflection::ResourceType *resource, const RHITexture *texture)
{
    if (!resource || resource->GetCategory() != ShaderReflection::ResourceTypeCategory::SampledImage ||
        !texture || !EnumHasAnyFlags(texture->GetDesc().usages, ImageUsageFlags::Sampled))
        Log::Fatal("Sampled binding requires a sampled image and texture");
    const auto type = static_cast<const ShaderReflection::SampledImage *>(resource)->GetSamplerType();
    const auto &desc = texture->GetDesc();
    const bool matches = type == ShaderReflection::SamplerType::TextureCube
        ? desc.dimension == TextureDimension::TextureCube && desc.arrayLayers == 6
        : desc.dimension == TextureDimension::Texture2D && desc.arrayLayers == 1;
    if (!matches) Log::Fatal("Shader sampler dimension does not match texture view");
}

RHITextureSubresourceRange ResolveTextureSubresourceRange(
    const RHITextureDesc &textureDesc, const RHITextureViewDesc &viewDesc)
{
    RHITextureSubresourceRange result = viewDesc.subresources;
    if (result.baseMipLevel >= textureDesc.mipLevels ||
        result.baseArrayLayer >= textureDesc.arrayLayers)
        Log::Fatal("RHI texture view base subresource exceeds its texture");
    if (result.mipLevelCount == RHITextureSubresourceRange::AllRemaining)
        result.mipLevelCount = textureDesc.mipLevels - result.baseMipLevel;
    if (result.arrayLayerCount == RHITextureSubresourceRange::AllRemaining)
        result.arrayLayerCount = textureDesc.arrayLayers - result.baseArrayLayer;
    if (result.mipLevelCount == 0 ||
        result.mipLevelCount > textureDesc.mipLevels - result.baseMipLevel ||
        result.arrayLayerCount == 0 ||
        result.arrayLayerCount > textureDesc.arrayLayers - result.baseArrayLayer)
        Log::Fatal("RHI texture view subresource range exceeds its texture");
    if (viewDesc.dimension == TextureDimension::Texture2D && result.arrayLayerCount != 1)
        Log::Fatal("A 2D texture view must select exactly one layer");
    if (viewDesc.dimension == TextureDimension::TextureCube &&
        (result.arrayLayerCount < 6 || (result.arrayLayerCount % 6) != 0))
        Log::Fatal("A cube texture view must select a multiple of six layers");
    return result;
}

RHITextureDesc ResolveTextureViewDesc(
    const RHITextureDesc &textureDesc, const RHITextureViewDesc &viewDesc)
{
    const RHITextureSubresourceRange range =
        ResolveTextureSubresourceRange(textureDesc, viewDesc);
    RHITextureDesc result = textureDesc;
    result.width = std::max(1u, result.width >> range.baseMipLevel);
    result.height = std::max(1u, result.height >> range.baseMipLevel);
    result.mipLevels = range.mipLevelCount;
    result.arrayLayers = range.arrayLayerCount;
    result.dimension = viewDesc.dimension;
    return result;
}


RHIBuffer::RHIBuffer(const RHIBufferDesc &desc)
    : RHIResource(RHIResourceType::Buffer), desc(desc)
{
    
}

ShaderKey CalcShaderKey(Buffer shaderCode)
{
	uint32 shaderCodeLen = shaderCode.Size<uint8>();
	uint32 shaderCodeCRC = Crc::MemCrc32(shaderCode);
	uint64 shaderKey = ((uint64)shaderCodeLen | ((uint64)shaderCodeCRC << 32));
    return shaderKey;
}

UniformParameterPath UniformParameterPath::Parse(const std::string &path)
{
    UniformParameterPath result;
    size_t i = 0;

    auto readIdent = [&]() -> std::string {
        if (i >= path.size() ||
            (!std::isalpha(static_cast<unsigned char>(path[i])) && path[i] != '_'))
            return {};
        const size_t start = i;
        while (i < path.size() &&
              (std::isalnum(static_cast<unsigned char>(path[i])) || path[i] == '_'))
            i++;
        return path.substr(start, i - start);
    };

    const std::string root = readIdent();
    if (root.empty())
    {
        Log::Error("Uniform parameter path must begin with an identifier: {}", path);
        return {};
    }
    result.elems.push_back({.type = PathElemType::Indent, .name = root});

    while (i < path.size())
    {
        if (path[i] == '[')
        {
            i++;
            const size_t start = i;
            while (i < path.size() && std::isdigit(static_cast<unsigned char>(path[i]))) i++;
            if (start == i || i >= path.size() || path[i] != ']')
            {
                Log::Error("Invalid array index in uniform parameter path: {}", path);
                return {};
            }
            uint64 index = 0;
            const auto text = std::string_view(path).substr(start, i - start);
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), index);
            if (error != std::errc{} || end != text.data() + text.size() ||
                index > std::numeric_limits<uint32>::max())
            {
                Log::Error("Uniform array index is out of range: {}", path);
                return {};
            }
            result.elems.push_back({
                .type = PathElemType::Index,
                .index = static_cast<uint32>(index)
            });
            i++;
        }
        else if (path[i] == '.')
        {
            ++i;
            const std::string identifier = readIdent();
            if (identifier.empty())
            {
                Log::Error("Expected an identifier after '.' in uniform parameter path: {}", path);
                return {};
            }
            result.elems.push_back({.type = PathElemType::Indent, .name = identifier});
        }
        else
        {
            Log::Error("Expected '.' or '[' in uniform parameter path: {}", path);
            return {};
        }
    }
    return result;
}

namespace
{
uint32 CheckedUniformBlockSize(const ShaderReflection::UniformBlock *uniformBlock)
{
    if (!uniformBlock) Log::Fatal("UniformBufferContent requires a uniform block");
    return uniformBlock->GetSize();
}

uint32 CheckedDynamicUniformBufferSize(uint32 maxSize, const ShaderReflection::UniformBlock *uniformBlock,
                                       uint32 alignment)
{
    if (!uniformBlock) Log::Fatal("DynamicUniformBufferContent requires a uniform block");
    if (maxSize == 0) Log::Fatal("DynamicUniformBufferContent requires at least one element");
    const uint64 byteSize = static_cast<uint64>(maxSize) * AlignUp(uniformBlock->GetSize(), alignment);
    if (byteSize > std::numeric_limits<uint32>::max())
        Log::Fatal("Dynamic uniform buffer content exceeds the supported size");
    return static_cast<uint32>(byteSize);
}
}

UniformBufferContent::UniformBufferContent(const ShaderReflection::UniformBlock *uniformBlock)
    : buffer(CheckedUniformBlockSize(uniformBlock)), uniformBlock(uniformBlock)
{
    memset(buffer.Data<uint8>(), 0, buffer.Size<uint8>());
}

namespace
{
struct ResolvedUniformParameter
{
    const ShaderReflection::Fundamental *type = nullptr;
    const ShaderReflection::UniformFieldLayout *layout = nullptr;
    uint32 offset = 0;
};

std::optional<ResolvedUniformParameter> ResolveUniformParameter(
    const ShaderReflection::UniformBlock *uniformBlock, const std::string &parameterPath)
{
    const UniformParameterPath parsedPath = UniformParameterPath::Parse(parameterPath);
    if (parsedPath.elems.empty())
    {
        Log::Error("Uniform parameter path cannot be empty: '{}'", parameterPath);
        return std::nullopt;
    }

    const ShaderReflection::DataType *currentType = uniformBlock->GetType();
    const ShaderReflection::UniformFieldLayout *currentLayout = &uniformBlock->GetLayout();
    uint32 offset = 0;

    for (const auto &element : parsedPath.elems)
    {
        if (element.type == UniformParameterPath::PathElemType::Indent)
        {
            if (currentType->GetCategory() != ShaderReflection::DataTypeCategory::Struct)
            {
                Log::Error("Invalid uniform path '{}': '{}' is not a struct", parameterPath, element.name);
                return std::nullopt;
            }
            const auto &fields = currentType->As<ShaderReflection::Struct>()->GetFields();
            const auto it = std::find_if(fields.begin(), fields.end(),
                [&](const auto &field) { return field->GetName() == element.name; });
            if (it == fields.end())
            {
                Log::Error("Invalid uniform path '{}': field '{}' was not found", parameterPath, element.name);
                return std::nullopt;
            }
            const size_t fieldIndex = std::distance(fields.begin(), it);
            if (fieldIndex >= currentLayout->children.size())
            {
                Log::Error("Uniform reflection layout mismatch for field '{}'", element.name);
                return std::nullopt;
            }
            offset += currentLayout->children[fieldIndex].offset;
            currentLayout = &currentLayout->children[fieldIndex];
            currentType = (*it)->GetTypeInfo();
        }
        else
        {
            if (!currentLayout->isArray || currentType->GetCategory() != ShaderReflection::DataTypeCategory::Array)
            {
                Log::Error("Invalid uniform path '{}': indexing a non-array value", parameterPath);
                return std::nullopt;
            }
            if (element.index >= currentLayout->arraySize)
            {
                Log::Error("Invalid uniform path '{}': array index {} exceeds size {}",
                           parameterPath, element.index, currentLayout->arraySize);
                return std::nullopt;
            }
            offset += element.index * currentLayout->elemStride;
            currentType = currentType->As<ShaderReflection::Array>()->GetElemType();
        }
    }

    if (currentType->GetCategory() != ShaderReflection::DataTypeCategory::Fundamental)
    {
        Log::Error("Invalid uniform path '{}': path does not resolve to a fundamental value", parameterPath);
        return std::nullopt;
    }

    return ResolvedUniformParameter{
        currentType->As<ShaderReflection::Fundamental>(), currentLayout, offset};
}

uint32 UniformStorageSize(const ResolvedUniformParameter &parameter)
{
    const ShaderFundamentalType kind = parameter.type->GetKind();
    if (kind == ShaderFundamentalType::Mat3) return parameter.layout->matrixStride * 3;
    if (kind == ShaderFundamentalType::Mat4) return parameter.layout->matrixStride * 4;
    return GetSizeOfShaderFundamentalType(kind);
}

bool ValidateUniformTransfer(const ResolvedUniformParameter &parameter, ShaderFundamentalType requestedType,
                             Buffer data, uint32 bufferSize)
{
    const ShaderFundamentalType reflectedType = parameter.type->GetKind();
    if (reflectedType != requestedType)
    {
        Log::Error("Uniform parameter type mismatch: reflected {}, requested {}",
                   static_cast<int>(reflectedType), static_cast<int>(requestedType));
        return false;
    }
    const uint32 packedSize = GetSizeOfShaderFundamentalType(reflectedType);
    if (!data || data.Size<uint8>() != packedSize)
    {
        Log::Error("Uniform parameter data size mismatch: expected {}, got {}", packedSize, data.Size<uint8>());
        return false;
    }
    if (parameter.offset > bufferSize || UniformStorageSize(parameter) > bufferSize - parameter.offset)
    {
        Log::Error("Uniform parameter reflection exceeds its backing buffer");
        return false;
    }
    return true;
}

void WriteUniformValue(uint8 *destination, const ResolvedUniformParameter &parameter, Buffer data)
{
    const ShaderFundamentalType kind = parameter.type->GetKind();
    destination += parameter.offset;
    if (kind == ShaderFundamentalType::Mat3)
    {
        const mat3 &matrix = *data.Data<mat3>();
        for (uint32 column = 0; column < 3; ++column)
            memcpy(destination + column * parameter.layout->matrixStride, &matrix[column][0], sizeof(float) * 3);
    }
    else if (kind == ShaderFundamentalType::Mat4)
    {
        const mat4 &matrix = *data.Data<mat4>();
        for (uint32 column = 0; column < 4; ++column)
            memcpy(destination + column * parameter.layout->matrixStride, &matrix[column][0], sizeof(float) * 4);
    }
    else
    {
        memcpy(destination, data.Data<void>(), data.Size<uint8>());
    }
}

ScopedBuffer ReadUniformValue(const uint8 *source, const ResolvedUniformParameter &parameter)
{
    const ShaderFundamentalType kind = parameter.type->GetKind();
    source += parameter.offset;
    ScopedBuffer result(GetSizeOfShaderFundamentalType(kind));
    if (kind == ShaderFundamentalType::Mat3)
    {
        auto *matrix = result.Data<mat3>();
        for (uint32 column = 0; column < 3; ++column)
            memcpy(&(*matrix)[column][0], source + column * parameter.layout->matrixStride, sizeof(float) * 3);
    }
    else if (kind == ShaderFundamentalType::Mat4)
    {
        auto *matrix = result.Data<mat4>();
        for (uint32 column = 0; column < 4; ++column)
            memcpy(&(*matrix)[column][0], source + column * parameter.layout->matrixStride, sizeof(float) * 4);
    }
    else
    {
        memcpy(result.Data<void>(), source, result.Size<uint8>());
    }
    return result;
}

}

void UniformBufferContent::SetParameter(const std::string &parameterPath, Buffer data, ShaderFundamentalType type)
{
    const auto parameter = ResolveUniformParameter(uniformBlock, parameterPath);
    if (!parameter || !ValidateUniformTransfer(*parameter, type, data, buffer.Size<uint8>())) return;
    WriteUniformValue(buffer.Data<uint8>(), *parameter, data);
}

ScopedBuffer UniformBufferContent::GetParameter(const std::string parameterPath, ShaderFundamentalType type)
{
    const auto parameter = ResolveUniformParameter(uniformBlock, parameterPath);
    if (!parameter) return {};
    ScopedBuffer sizeProbe(GetSizeOfShaderFundamentalType(type));
    if (!ValidateUniformTransfer(*parameter, type, sizeProbe, buffer.Size<uint8>())) return {};
    return ReadUniformValue(buffer.Data<uint8>(), *parameter);
}

DynamicUniformBufferContent::DynamicUniformBufferContent(uint32 maxSize, const ShaderReflection::UniformBlock *uniformBlock, uint32 minUniformBufferOffsetAlignment)
    : uniformBlock(uniformBlock), minUniformBufferOffsetAlignment(minUniformBufferOffsetAlignment), maxElementCount(maxSize),
      buffer(CheckedDynamicUniformBufferSize(maxSize, uniformBlock, minUniformBufferOffsetAlignment))
{
}

void DynamicUniformBufferContent::SetParameter(uint32 index, const std::string &parameterPath, Buffer data, ShaderFundamentalType type)
{
    if (index >= maxElementCount)
    {
        Log::Fatal("{}", std::format(
            "Dynamic uniform buffer index {} exceeds capacity {}", index, maxElementCount));
    }
    const auto parameter = ResolveUniformParameter(uniformBlock, parameterPath);
    if (!parameter || !ValidateUniformTransfer(*parameter, type, data, uniformBlock->GetSize())) return;
    const uint32 stride = AlignUp(uniformBlock->GetSize(), minUniformBufferOffsetAlignment);
    WriteUniformValue(buffer.Data<uint8>() + index * stride, *parameter, data);
}


}
