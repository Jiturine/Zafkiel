#include "Function/Render/Material.h"
#include "Function/RHI/RHICommandList.h"
#include "Resource/AssetManager.h"
#include "Resource/MaterialAsset.h"

namespace Zafkiel
{

MaterialDesc CreatePBRMaterialDesc(const Ref<RHIFragmentShader> &fragmentShader)
{
    const auto *materialBlock = static_cast<const ShaderReflection::UniformBlock *>(
        fragmentShader->GetResourceTable().GetResourceType("MaterialUBO"));
    return MaterialDesc{
        .uniformBlocks = {{
            .name = "uMaterial",
            .type = materialBlock,
            .paramMap = {
                {"DiffuseTexCoord", "diffuseTexCoord"},
                {"NormalTexCoord", "normalTexCoord"},
                {"MetalnessTexCoord", "metalnessTexCoord"},
                {"RoughnessTexCoord", "roughnessTexCoord"},
                {"BaseColorFactor", "baseColorFactor"},
                {"SurfaceFactors", "surfaceFactors"},
            },
            .vec4Defaults = {{"baseColorFactor", vec4(1)}, {"surfaceFactors", vec4(1, 1, 0, 0)}},
        }},
        .textureMap = {
            {"DiffuseTexture", "uDiffuseTexture"},
            {"NormalTexture", "uNormalTexture"},
            {"MetalnessTexture", "uMetalnessTexture"},
            {"RoughnessTexture", "uRoughnessTexture"},
        },
    };
}

Material::Material(AssetHandle materialAssetHandle, const MaterialDesc &desc)
{
    auto materialAsset = AssetManager::Instance().GetAsset(materialAssetHandle).As<MaterialAsset>();

    auto &materialParams = materialAsset->GetParameters();

    for (auto &uniformBlockInfo : desc.uniformBlocks)
    {
        if (!uniformBlockInfo.type)
            Log::Fatal("Material uniform block description has no reflected type");
        RHIBufferDesc uniformBufferDesc
        {
            .size = uniformBlockInfo.type->GetSize(),
            .usages = BufferUsageFlags::UniformBuffer | BufferUsageFlags::Dynamic | BufferUsageFlags::CPUAccessible,
        };

        auto uniformBuffer = GlobalRHICmdList->CreateBuffer(uniformBufferDesc);

        uniformBuffers[uniformBlockInfo.name] = uniformBuffer;

        auto uniformBufferContent = CreateRef<UniformBufferContent>(uniformBlockInfo.type);
        
        for (const auto &[name, value] : uniformBlockInfo.vec4Defaults)
            uniformBufferContent->SetParameter(name, value, ShaderFundamentalType::Float4);

        for (auto &[materialParamName, uniformBufferParamName] : uniformBlockInfo.paramMap)
        {
            const auto parameter = materialParams.find(materialParamName);
            if (parameter == materialParams.end())
            {
                // 材质选择项通常默认取零，例如选择第 0 套纹理坐标 UV0。
                Log::Warn("Material is missing optional parameter: {}", materialParamName);
                continue;
            }
            const auto &materialParamValue = parameter->second;

            switch (materialParamValue.type)
            {
                using enum MaterialAssetParameterType;
            case UInt: uniformBufferContent->SetParameter(uniformBufferParamName, materialParamValue.uintValue, ShaderFundamentalType::UInt); break;
            case Vec3: uniformBufferContent->SetParameter(uniformBufferParamName, materialParamValue.vec3Value, ShaderFundamentalType::Float3); break;
            case Vec4: uniformBufferContent->SetParameter(uniformBufferParamName, materialParamValue.vec4Value, ShaderFundamentalType::Float4); break;
            case Mat3: uniformBufferContent->SetParameter(uniformBufferParamName, materialParamValue.mat3Value, ShaderFundamentalType::Mat3); break;
            case Mat4: uniformBufferContent->SetParameter(uniformBufferParamName, materialParamValue.mat4Value, ShaderFundamentalType::Mat4); break;
            default: Log::Error("Material parameter has an incompatible uniform type: {}", materialParamName); break;
            }
        }

        GlobalRHICmdList->UpdateUniformBuffer(uniformBuffer.get(), uniformBufferContent->GetData());
    }

    for (auto &[materialTextureName, shaderTextureName] : desc.textureMap)
    {
        if (!materialParams.contains(materialTextureName))
        {
            Log::Warn("Material doesn't have texture: {} !", materialTextureName);
            continue;
        }

        const MaterialAssetParameter &parameter = materialParams.at(materialTextureName);
        if (parameter.type != MaterialAssetParameterType::SampledImage)
        {
            Log::Error("Material parameter is not a sampled image: {}", materialTextureName);
            continue;
        }
        auto textureAsset = AssetManager::Instance().GetAsset(parameter.assetHandle).As<Texture2DAsset>();
        if (!textureAsset) continue; // 纹理不存在时，由 Pass 绑定默认备用纹理。

        RHITextureDesc textureDesc
        {
            .width = textureAsset->GetWidth(),
            .height = textureAsset->GetHeight(),
            .format = textureAsset->GetFormat(),
            .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload,
            .initialState = RHITextureState::ShaderReadGraphics(),
            // TODO: 其他参数也应该在TextureAsset中
        };

        textures[shaderTextureName] = GlobalRHICmdList->CreateTexture(textureDesc, textureAsset->GetBuffer());
    }
}

}
