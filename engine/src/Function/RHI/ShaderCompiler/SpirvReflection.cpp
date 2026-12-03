#include "Function/RHI/ShaderCompiler/SpirvReflection.h"
#include "Function/RHI/ShaderReflection.h"

namespace Zafkiel::ShaderReflection
{

static std::unordered_map<ShaderStage::Stage, uint32> shaderStageBindingOffset
{
    {ShaderStage::Vertex, 0},
    {ShaderStage::Fragment, 16},
    {ShaderStage::Geometry, 32},
    {ShaderStage::Compute, 0},
};

static ResourceAccess GetResourceAccess(const spirv_cross::Compiler &compiler, uint32 id)
{
    const bool nonReadable = compiler.has_decoration(id, spv::DecorationNonReadable);
    const bool nonWritable = compiler.has_decoration(id, spv::DecorationNonWritable);
    if (nonWritable && !nonReadable) return ResourceAccess::ReadOnly;
    if (nonReadable && !nonWritable) return ResourceAccess::WriteOnly;
    return ResourceAccess::ReadWrite;
}

SpirvReflection::SpirvReflection(Buffer spirvCode, std::vector<std::string> staticUniformBuffers, GraphicsAPI api, ShaderStage::Stage stage)
{
    compiler = CreateScope<spirv_cross::Compiler>(spirvCode.Data<uint32>(), spirvCode.Size<uint32>());

    shaderResourceTable = CreateScope<ShaderResourceTable>();
    shaderResourceTable->staticUniformBuffers = MoveTemp(staticUniformBuffers);

    // 获取着色器资源
    spirv_cross::ShaderResources resources = compiler->get_shader_resources();

    // 处理 Uniform Buffers
    for (const auto &ubo : resources.uniform_buffers)
    {
        const auto &type = compiler->get_type(ubo.type_id);
        std::string name = compiler->get_name(ubo.id);

        std::string typeName = ubo.name;

        // 获取 set 和 binding
        uint32 set = compiler->get_decoration(ubo.id, spv::DecorationDescriptorSet);
        uint32 binding = compiler->get_decoration(ubo.id, spv::DecorationBinding);

        if (api == GraphicsAPI::OpenGL)
        {
            const uint32 offset = shaderStageBindingOffset.at(stage);
            if (binding < offset)
                Log::Fatal("OpenGL uniform binding is below its shader-stage binding range");
            binding -= offset;
        }
        else if (set != static_cast<uint32>(stage == ShaderStage::Compute ? 0 : stage))
            Log::Fatal("Vulkan shader descriptor set must match its shader stage");

        // 解析结构体类型
        auto structType = ParseStructType(*compiler, type)->As<ShaderReflection::Struct>();

        // 计算 Uniform Buffer 布局
        ShaderReflection::UniformFieldLayout layout;
        CalculateUniformFieldLayout(*compiler, type, structType, layout);

        // 获取布局规则
        ShaderReflection::LayoutRule layoutRule = ShaderReflection::LayoutRule::Std140; // SPIR-V 默认使用 std140

        // 创建 UniformBlock 类型
        shaderResourceTable->customResourceTypes[typeName] = CreateScope<ShaderReflection::UniformBlock>(typeName, layoutRule, structType, layout);

        // 存储资源信息
        if (binding >= shaderResourceTable->resourceTypeInfos.size())
        {
            shaderResourceTable->resourceTypeInfos.resize(binding + 1);
        }

        if (shaderResourceTable->resourceTypeInfos[binding].type)
            Log::Fatal("Multiple shader resources use the same binding");
        shaderResourceTable->resourceTypeInfos[binding] = {name, shaderResourceTable->customResourceTypes.at(typeName).get()};
        if (!shaderResourceTable->resourceNameToBinding.emplace(name, binding).second)
            Log::Fatal("Multiple shader resources use the same name");
    }

    // 处理 Sampled Images (纹理)
    for (const auto &image : resources.sampled_images)
    {
        std::string name = compiler->get_name(image.id);

        // 获取 set 和 binding
        uint32 set = compiler->get_decoration(image.id, spv::DecorationDescriptorSet);
        uint32 binding = compiler->get_decoration(image.id, spv::DecorationBinding);

        if (api == GraphicsAPI::OpenGL)
        {
            const uint32 offset = shaderStageBindingOffset.at(stage);
            if (binding < offset)
                Log::Fatal("OpenGL image binding is below its shader-stage binding range");
            binding -= offset;
        }
        else if (set != static_cast<uint32>(stage == ShaderStage::Compute ? 0 : stage))
            Log::Fatal("Vulkan shader descriptor set must match its shader stage");

        const auto &type = compiler->get_type(image.type_id);
        const auto &imageType = type.image;

        // 确定采样器类型
        if ((imageType.dim != spv::Dim2D && imageType.dim != spv::DimCube) || imageType.arrayed || !type.array.empty())
            Log::Fatal("Only non-arrayed Texture2D and TextureCube sampled resources are supported");
        const auto samplerType = imageType.dim == spv::DimCube
            ? ShaderReflection::SamplerType::TextureCube : ShaderReflection::SamplerType::Texture2D;

        // 存储资源信息
        if (binding >= shaderResourceTable->resourceTypeInfos.size())
        {
            shaderResourceTable->resourceTypeInfos.resize(binding + 1);
        }

        if (shaderResourceTable->resourceTypeInfos[binding].type)
            Log::Fatal("Multiple shader resources use the same binding");
        shaderResourceTable->resourceTypeInfos[binding] = {name, ShaderReflection::GetSampledImageType(samplerType)};
        if (!shaderResourceTable->resourceNameToBinding.emplace(name, binding).second)
            Log::Fatal("Multiple shader resources use the same name");
    }


    for (const auto &storageBuffer : resources.storage_buffers)
    {
        const std::string name = compiler->get_name(storageBuffer.id);
        uint32 set = compiler->get_decoration(storageBuffer.id, spv::DecorationDescriptorSet);
        uint32 binding = compiler->get_decoration(storageBuffer.id, spv::DecorationBinding);
        if (api == GraphicsAPI::OpenGL)
        {
            const uint32 offset = shaderStageBindingOffset.at(stage);
            if (binding < offset) Log::Fatal("OpenGL storage-buffer binding is below its shader-stage range");
            binding -= offset;
        }
        else if (set != static_cast<uint32>(stage == ShaderStage::Compute ? 0 : stage))
            Log::Fatal("Vulkan shader descriptor set must match its shader stage");

        if (binding >= shaderResourceTable->resourceTypeInfos.size())
            shaderResourceTable->resourceTypeInfos.resize(binding + 1);
        const std::string typeName = std::format("StorageBuffer_{}", binding);
        shaderResourceTable->customResourceTypes[typeName] =
            CreateScope<StorageBuffer>(GetResourceAccess(*compiler, storageBuffer.id));
        shaderResourceTable->resourceTypeInfos[binding] =
            {name, shaderResourceTable->customResourceTypes.at(typeName).get()};
        if (!shaderResourceTable->resourceNameToBinding.emplace(name, binding).second)
            Log::Fatal("Multiple shader resources use the same name");
    }

    for (const auto &storageImage : resources.storage_images)
    {
        const std::string name = compiler->get_name(storageImage.id);
        uint32 set = compiler->get_decoration(storageImage.id, spv::DecorationDescriptorSet);
        uint32 binding = compiler->get_decoration(storageImage.id, spv::DecorationBinding);
        if (api == GraphicsAPI::OpenGL)
        {
            const uint32 offset = shaderStageBindingOffset.at(stage);
            if (binding < offset) Log::Fatal("OpenGL storage-image binding is below its shader-stage range");
            binding -= offset;
        }
        else if (set != static_cast<uint32>(stage == ShaderStage::Compute ? 0 : stage))
            Log::Fatal("Vulkan shader descriptor set must match its shader stage");

        const auto &type = compiler->get_type(storageImage.type_id);
        if (type.image.dim != spv::Dim2D || type.image.arrayed || !type.array.empty())
            Log::Fatal("Only non-arrayed Texture2D storage images are supported");
        if (binding >= shaderResourceTable->resourceTypeInfos.size())
            shaderResourceTable->resourceTypeInfos.resize(binding + 1);
        const std::string typeName = std::format("StorageImage_{}", binding);
        shaderResourceTable->customResourceTypes[typeName] =
            CreateScope<StorageImage>(GetResourceAccess(*compiler, storageImage.id));
        shaderResourceTable->resourceTypeInfos[binding] =
            {name, shaderResourceTable->customResourceTypes.at(typeName).get()};
        if (!shaderResourceTable->resourceNameToBinding.emplace(name, binding).second)
            Log::Fatal("Multiple shader resources use the same name");
    }

    // 统计 buffer 和 image 数量
    uint32 bufferCount = 0, imageCount = 0;
    for (const auto &resourceInfo : shaderResourceTable->resourceTypeInfos)
    {
        if (!resourceInfo.type)
            Log::Fatal("Sparse shader resource bindings are not supported");
        if (resourceInfo.type->GetCategory() == ShaderReflection::ResourceTypeCategory::UniformBlock)
        {
            bufferCount++;
        }
        else if (resourceInfo.type->GetCategory() == ShaderReflection::ResourceTypeCategory::SampledImage)
        {
            imageCount++;
        }
        else if (resourceInfo.type->GetCategory() == ShaderReflection::ResourceTypeCategory::StorageBuffer)
        {
            bufferCount++;
        }
        else if (resourceInfo.type->GetCategory() == ShaderReflection::ResourceTypeCategory::StorageImage)
        {
            imageCount++;
        }
    }
    shaderResourceTable->bufferCount = bufferCount;
    shaderResourceTable->imageCount = imageCount;
}

std::optional<ShaderVertexInput> SpirvReflection::GetVertexInputLayout()
{
    spirv_cross::ShaderResources resources = compiler->get_shader_resources();

    if (resources.stage_inputs.empty())
    {
        return std::nullopt;
    }

    ShaderVertexInput vertexInput;
    uint32 offset = 0;

    for (const auto &input : resources.stage_inputs)
    {
        const auto &type = compiler->get_type(input.type_id);

        // 解析基础数据类型
        auto dataType = ParseFundamentalType(*compiler, type);
        if (!dataType)
        {
            Log::Fatal("Failed to parse vertex input type");
        }

        auto fundamentalKind = dataType->As<ShaderReflection::Fundamental>()->GetKind();

        ShaderVertexInput::InputLayout elementLayout
        {
            .name = compiler->get_name(input.id),
            .location = compiler->get_decoration(input.id, spv::DecorationLocation),
            .size = GetSizeOfShaderFundamentalType(fundamentalKind),
            .offset = offset,
            .type = fundamentalKind
        };

        vertexInput.inputs.push_back(elementLayout);
        offset += elementLayout.size;
    }

    vertexInput.stride = offset;
    return vertexInput;
}

const ShaderReflection::DataType *SpirvReflection::ParseDataType(const spirv_cross::Compiler &compiler, uint32 typeId)
{
    const auto &type = compiler.get_type(typeId);

    if (!type.array.empty())
    {
        return ParseArrayType(compiler, type);
    }
    else if (type.basetype == spirv_cross::SPIRType::Struct)
    {
        return ParseStructType(compiler, type);
    }
    else if (type.basetype == spirv_cross::SPIRType::Float || type.basetype == spirv_cross::SPIRType::Int || type.basetype == spirv_cross::SPIRType::UInt)
    {
        return ParseFundamentalType(compiler, type);
    }
    else
    {
        Log::Fatal("Unknown reflected shader data type");
    }
}

const ShaderReflection::DataType *SpirvReflection::ParseStructType(const spirv_cross::Compiler &compiler, const spirv_cross::SPIRType &structType)
{
    // 尝试从类型 ID 获取结构体名称
    std::string structName = compiler.get_name(structType.self);

    if (structName.empty())
    {
        // 为匿名结构体生成名称
        static uint32 anonymousStructCounter = 0;
        structName = "AnonymousStruct_" + std::to_string(anonymousStructCounter++);
    }

    // 检查是否已经解析过
    if (shaderResourceTable->customDataTypes.contains(structName))
    {
        return shaderResourceTable->customDataTypes[structName].get();
    }

    // 创建新的结构体类型
    auto structTypeObj = CreateScope<ShaderReflection::Struct>(structName);

    // 解析每个成员
    for (uint32 i = 0; i < structType.member_types.size(); i++)
    {
        uint32 memberTypeId = structType.member_types[i];
        std::string memberName = compiler.get_member_name(structType.self, i);

        auto memberType = ParseDataType(compiler, memberTypeId);
        if (!memberType)
        {
            Log::Fatal("Failed to parse reflected struct member type");
        }

        auto field = std::make_shared<ShaderReflection::Field>(memberName, structTypeObj.get(), memberType);
        structTypeObj->AddField(field);
    }

    shaderResourceTable->customDataTypes[structName] = MoveTemp(structTypeObj);
    return shaderResourceTable->customDataTypes[structName].get();
}

const ShaderReflection::DataType *SpirvReflection::ParseArrayType(const spirv_cross::Compiler &compiler, const spirv_cross::SPIRType &arrayType)
{
    const ShaderReflection::DataType *elementType = nullptr;
    if (arrayType.parent_type != 0)
    {
        elementType = ParseDataType(compiler, arrayType.parent_type);
    }
    else if (arrayType.basetype == spirv_cross::SPIRType::Struct)
    {
        elementType = ParseStructType(compiler, arrayType);
    }
    else
    {
        elementType = ParseFundamentalType(compiler, arrayType);
    }

    if (!elementType) return nullptr;

    const std::string arrayName = std::format("Array_{}", static_cast<uint32>(arrayType.self));
    if (!shaderResourceTable->customDataTypes.contains(arrayName))
        shaderResourceTable->customDataTypes[arrayName] =
            CreateScope<ShaderReflection::Array>(arrayName, elementType);
    return shaderResourceTable->customDataTypes[arrayName].get();
}

const ShaderReflection::DataType *SpirvReflection::ParseFundamentalType(const spirv_cross::Compiler &compiler, const spirv_cross::SPIRType &fundamentalType)
{
    using namespace spirv_cross;
    using namespace ShaderReflection;

    if (fundamentalType.basetype == SPIRType::Float)
    {
        if (fundamentalType.columns == 1)
        {
            switch (fundamentalType.vecsize)
            {
                case 1: return GetFundamentalType(FundamentalKind::Float);
                case 2: return GetFundamentalType(FundamentalKind::Float2);
                case 3: return GetFundamentalType(FundamentalKind::Float3);
                case 4: return GetFundamentalType(FundamentalKind::Float4);
            }
        }
        else if (fundamentalType.columns == fundamentalType.vecsize)
        {
            // 矩阵类型
            switch (fundamentalType.columns)
            {
                case 3: return GetFundamentalType(FundamentalKind::Mat3);
                case 4: return GetFundamentalType(FundamentalKind::Mat4);
            }
        }
    }
    else if (fundamentalType.basetype == SPIRType::Int)
    {
        if (fundamentalType.columns == 1)
        {
            switch (fundamentalType.vecsize)
            {
                case 1: return GetFundamentalType(FundamentalKind::Int);
                case 2: return GetFundamentalType(FundamentalKind::Int2);
                case 3: return GetFundamentalType(FundamentalKind::Int3);
                case 4: return GetFundamentalType(FundamentalKind::Int4);
            }
        }
    }
    else if (fundamentalType.basetype == SPIRType::UInt)
    {
        if (fundamentalType.columns == 1)
        {
            switch (fundamentalType.vecsize)
            {
                case 1: return GetFundamentalType(FundamentalKind::UInt);
                case 2: return GetFundamentalType(FundamentalKind::UInt2);
                case 3: return GetFundamentalType(FundamentalKind::UInt3);
                case 4: return GetFundamentalType(FundamentalKind::UInt4);
            }
        }
    }

    Log::Fatal("Unsupported reflected shader fundamental type");
}

void SpirvReflection::CalculateUniformFieldLayout(const spirv_cross::Compiler &compiler, const spirv_cross::SPIRType &type, const ShaderReflection::DataType *customType, ShaderReflection::UniformFieldLayout &layout)
{
    // 清空现有数据
    layout.children.clear();

    if (type.basetype == spirv_cross::SPIRType::Struct)
    {
        auto structType = customType->As<ShaderReflection::Struct>();

        // 计算结构体的总大小
        layout.size = compiler.get_declared_struct_size(type);

        // 递归计算每个成员的布局
        for (uint32 i = 0; i < type.member_types.size(); i++)
        {
            const auto &memberType = compiler.get_type(type.member_types[i]);
            auto memberCustomType = structType->GetFields()[i]->GetTypeInfo();

            // 获取成员的 offset（相对于结构体起始位置）
            uint32 memberOffset = compiler.type_struct_member_offset(type, i);

            // 创建成员布局
            ShaderReflection::UniformFieldLayout memberLayout;
            memberLayout.offset = memberOffset;

            const bool isArray = !memberType.array.empty();
            const ShaderReflection::DataType *elementCustomType = memberCustomType;
            const spirv_cross::SPIRType *elementSpirvType = &memberType;
            if (isArray && memberCustomType->GetCategory() == ShaderReflection::DataTypeCategory::Array)
            {
                elementCustomType = memberCustomType->As<ShaderReflection::Array>()->GetElemType();
                if (memberType.parent_type != 0)
                    elementSpirvType = &compiler.get_type(memberType.parent_type);
            }

            // 根据成员类型计算大小和递归布局
            if (elementSpirvType->basetype == spirv_cross::SPIRType::Struct)
            {
                // 嵌套结构体：递归计算其内部布局
                CalculateUniformFieldLayout(compiler, *elementSpirvType, elementCustomType, memberLayout);
            }
            else
            {
                // 基础类型：直接获取大小
                memberLayout.size = compiler.get_declared_struct_member_size(type, i);

                // 处理矩阵
                if (elementSpirvType->columns > 1)
                {
                    // 获取矩阵步长
                    memberLayout.matrixStride = compiler.type_struct_member_matrix_stride(type, i);
                }
            }

            if (isArray)
            {
                if (memberType.array.size() != 1)
                    Log::Fatal("Multi-dimensional uniform arrays are not supported");
                memberLayout.isArray = true;
                memberLayout.arraySize = memberType.array[0];
                memberLayout.elemStride = compiler.type_struct_member_array_stride(type, i);
                memberLayout.size = memberLayout.elemStride * memberLayout.arraySize;
            }

            layout.children.push_back(memberLayout);
        }
    }
    else
    {
        Log::Fatal("Uniform field layout calculation requires a struct type");
    }
}

}
