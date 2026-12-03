#include "Function/RHI/Backends/Vulkan/VulkanPipeline.h"
#include "Function/RHI/RHICommandList.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Function/RHI/Backends/Vulkan/VulkanShader.h"
#include "Function/RHI/Backends/Vulkan/VulkanTexture.h"
#include "Function/RHI/Backends/Vulkan/VulkanBuffer.h"

namespace Zafkiel 
{

vk::PipelineBindPoint PipelineTypeToVulkanBindPoint(PipelineType type)
{
    switch (type)
    {
        using enum PipelineType;
    case Graphics: return vk::PipelineBindPoint::eGraphics;
    case Compute: return vk::PipelineBindPoint::eCompute;
    default:
        { Log::Error("Unsupported Vulkan pipeline type"); return vk::PipelineBindPoint::eGraphics; }
    }
}

vk::PrimitiveTopology PrimitiveTopologyToVulkanType(PrimitiveTopology type)
{
    switch (type)
    {
        using enum PrimitiveTopology;
	case Points: return vk::PrimitiveTopology::ePointList;
	case Lines: return vk::PrimitiveTopology::eLineList;
	case Triangles: return vk::PrimitiveTopology::eTriangleList;
	case LineStrip: return vk::PrimitiveTopology::eLineStrip;
	case TriangleStrip: return vk::PrimitiveTopology::eTriangleStrip;
	case TriangleFan: return vk::PrimitiveTopology::eTriangleFan;
    default:
        { Log::Error("Unknown Vulkan primitive topology"); return vk::PrimitiveTopology::ePointList; }
    }
}

vk::CullModeFlagBits CullModeToVulkanType(CullMode mode)
{
    switch (mode)
    {
        using enum CullMode;
    case Front: return vk::CullModeFlagBits::eFront;
    case Back: return vk::CullModeFlagBits::eBack;
    case FrontAndBack: return vk::CullModeFlagBits::eFrontAndBack;
    case None: return vk::CullModeFlagBits::eNone;
    default: Log::Fatal("Unknown Vulkan cull mode");
    }
}

vk::FrontFace FrontFaceToVulkanType(FrontFace type)
{
    switch (type)
    {
        using enum FrontFace;
    case CounterClockWise: return vk::FrontFace::eCounterClockwise;
    case ClockWise: return vk::FrontFace::eClockwise;
    default: Log::Fatal("Unknown Vulkan front face");
    }
}


vk::PolygonMode PolygonModeToVulkanType(PolygonMode mode)
{
    switch (mode)
    {
        using enum PolygonMode;
    case Fill: return vk::PolygonMode::eFill;
    case Wireframe: return vk::PolygonMode::eLine;
    default: Log::Fatal("Unknown Vulkan polygon mode");
    }
}


VulkanPipeline::VulkanPipeline(PipelineType pipelineType)
    : pipelineLayout(nullptr), pipeline(nullptr), pipelineType(pipelineType)
{
}

VulkanGraphicsPipeline::VulkanGraphicsPipeline(const RHIGraphicsPipelineDesc &desc, VulkanDevice &device)
    : RHIGraphicsPipeline(desc), VulkanPipeline(PipelineType::Graphics), device(device)
{
    if (desc.shaders.size() <= ShaderStage::Fragment || !desc.shaders[ShaderStage::Vertex] ||
        !desc.shaders[ShaderStage::Fragment])
        Log::Fatal("Vulkan graphics pipeline requires vertex and fragment shaders");
    const size_t attachmentCount = desc.renderTargetDesc.colorAttachmentDescs.size() +
                                   (desc.renderTargetDesc.depthStencilAttachmentDesc ? 1 : 0);
    if (attachmentCount == 0 || attachmentCount > MaxRenderTargets)
        Log::Fatal("Vulkan graphics pipeline has an invalid attachment count");
    std::vector<RHIShader *> tmpShaders;
    for (auto shader : desc.shaders)
        tmpShaders.push_back(shader);

    pipelineState = CreateScope<VulkanPipelineState>(tmpShaders, *this, device);

    vk::GraphicsPipelineCreateInfo createInfo;

    // 顶点输入阶段
    vk::PipelineVertexInputStateCreateInfo vertexInputState;

    auto vertexShader = static_cast<VulkanVertexShader *>(desc.shaders[ShaderStage::Vertex]);

    auto &vertexInput = vertexShader->GetVertexInput();
    std::vector<vk::VertexInputAttributeDescription> attributes;
    for (const auto &element : vertexInput.inputs)
    {
        const uint32 columnCount = element.type == ShaderFundamentalType::Mat3 ? 3u :
                                   element.type == ShaderFundamentalType::Mat4 ? 4u : 1u;
        const ShaderFundamentalType columnType = element.type == ShaderFundamentalType::Mat3
            ? ShaderFundamentalType::Float3
            : element.type == ShaderFundamentalType::Mat4 ? ShaderFundamentalType::Float4 : element.type;
        const uint32 columnSize = ShaderDataTypeSize(columnType);
        for (uint32 column = 0; column < columnCount; ++column)
        {
            vk::VertexInputAttributeDescription attribute;
            attribute.setBinding(0)
                     .setFormat(ShaderDataTypeToVulkanFormat(columnType))
                     .setLocation(element.location + column)
                     .setOffset(element.offset + column * columnSize);
            attributes.push_back(attribute);
        }
    }
    vk::VertexInputBindingDescription binding;
    binding.setBinding(0)
           .setInputRate(vk::VertexInputRate::eVertex)
           .setStride(vertexInput.stride);

    vertexInputState.setVertexAttributeDescriptions(attributes);
    vertexInputState.setVertexBindingDescriptions(binding);

    createInfo.setPVertexInputState(&vertexInputState);

    // 顶点组装阶段
    vk::PipelineInputAssemblyStateCreateInfo inputAssembly;
    inputAssembly.setPrimitiveRestartEnable(false)
                 .setTopology(PrimitiveTopologyToVulkanType(desc.primitiveTopology));
    createInfo.setPInputAssemblyState(&inputAssembly);

    // 配置着色器
    std::vector<vk::PipelineShaderStageCreateInfo> shaderStages(2);
    shaderStages[0].setStage(vk::ShaderStageFlagBits::eVertex)
                   .setModule(static_cast<VulkanVertexShader *>(desc.shaders[ShaderStage::Vertex])->GetShaderModule())
                   .setPName("main");
    shaderStages[1].setStage(vk::ShaderStageFlagBits::eFragment)
                   .setModule(static_cast<VulkanFragmentShader *>(desc.shaders[ShaderStage::Fragment])->GetShaderModule())
                   .setPName("main");
    createInfo.setStages(shaderStages);

    // 配置视口 (动态视口)
    vk::PipelineViewportStateCreateInfo viewportState;
    viewportState.setViewportCount(1)
                 .setScissorCount(1);
    createInfo.setPViewportState(&viewportState);

    vk::PipelineDynamicStateCreateInfo dynamicState;
    std::vector<vk::DynamicState> dynamicStates = { vk::DynamicState::eViewport, vk::DynamicState::eScissor };
    dynamicState.setDynamicStates(dynamicStates);
    createInfo.setPDynamicState(&dynamicState);

    // 光栅化阶段
    vk::PipelineRasterizationStateCreateInfo rast;
    rast.setRasterizerDiscardEnable(false)
        .setCullMode(CullModeToVulkanType(desc.cullMode))
        .setFrontFace(FrontFaceToVulkanType(desc.frontFace))
        .setPolygonMode(PolygonModeToVulkanType(desc.polygonMode))
        .setLineWidth(1);
    createInfo.setPRasterizationState(&rast);

    // 配置多重采样
    uint32 sampleCount = 1;
    if (!desc.renderTargetDesc.colorAttachmentDescs.empty())
        sampleCount = desc.renderTargetDesc.colorAttachmentDescs.front().sampleCount;
    else if (desc.renderTargetDesc.depthStencilAttachmentDesc.has_value())
        sampleCount = desc.renderTargetDesc.depthStencilAttachmentDesc->sampleCount;

    for (const auto &attachment : desc.renderTargetDesc.colorAttachmentDescs)
    {
        if (attachment.sampleCount != sampleCount)
            Log::Fatal("All graphics pipeline attachments must use the same sample count");
    }
    if (desc.renderTargetDesc.depthStencilAttachmentDesc.has_value() &&
        desc.renderTargetDesc.depthStencilAttachmentDesc->sampleCount != sampleCount)
    {
        Log::Fatal("Depth and color attachments must use the same sample count");
    }

    vk::PipelineMultisampleStateCreateInfo multisample;
    multisample.setSampleShadingEnable(false)
               .setRasterizationSamples(SampleCountToVulkanType(sampleCount));
    createInfo.setPMultisampleState(&multisample);

    // 融混阶段
    vk::PipelineColorBlendStateCreateInfo blend;
    std::vector<vk::PipelineColorBlendAttachmentState> attachments(desc.renderTargetDesc.colorAttachmentDescs.size());
    for (size_t i = 0; i < desc.renderTargetDesc.colorAttachmentDescs.size(); i++)
    {
        auto &colorAttachmentDesc = desc.renderTargetDesc.colorAttachmentDescs[i];
        attachments[i].setBlendEnable(colorAttachmentDesc.blendEnable)
                      .setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);
        if (colorAttachmentDesc.blendEnable)
        {
            if (colorAttachmentDesc.blendFunc == BlendFunc::Normal)
            {
                attachments[i].setSrcColorBlendFactor(vk::BlendFactor::eSrcAlpha)
                              .setDstColorBlendFactor(vk::BlendFactor::eOneMinusSrcAlpha)
                              .setColorBlendOp(vk::BlendOp::eAdd)
                              .setSrcAlphaBlendFactor(vk::BlendFactor::eOne)
                              .setDstAlphaBlendFactor(vk::BlendFactor::eZero)
                              .setAlphaBlendOp(vk::BlendOp::eAdd);
            }
            else Log::Fatal("Unsupported Vulkan blend function");
        }
    }
    blend.setLogicOpEnable(false)
         .setAttachments(attachments);
    createInfo.setPColorBlendState(&blend);

    // 深度测试
    vk::PipelineDepthStencilStateCreateInfo depthStencil;
    depthStencil.setDepthTestEnable(desc.depthTest)
                .setDepthWriteEnable(desc.depthTest)
                .setDepthCompareOp(vk::CompareOp::eLess)
                .setDepthBoundsTestEnable(false); // TODO: 设置
                // .setMinDepthBounds(0.0f)
                // .setMaxDepthBounds(1.0f);
    createInfo.setPDepthStencilState(&depthStencil);

    // 设置layout
    vk::PipelineLayoutCreateInfo pipelineLayoutCreateInfo;
    std::vector<vk::DescriptorSetLayout> setLayouts;
    {
        auto vertexShader = static_cast<VulkanVertexShader *>(desc.shaders[ShaderStage::Vertex]);
        auto &setLayout = device.GetDescriptorManager().GetOrCreateDescriptorSetLayout(vertexShader);
        setLayouts.push_back(*setLayout);
    }

    {
        auto fragmentShader = static_cast<VulkanFragmentShader *>(desc.shaders[ShaderStage::Fragment]);
        auto &setLayout = device.GetDescriptorManager().GetOrCreateDescriptorSetLayout(fragmentShader);
        setLayouts.push_back(*setLayout);
    }
    pipelineLayoutCreateInfo.setSetLayouts(setLayouts);
    
    pipelineLayout = device.GetHandle().createPipelineLayout(pipelineLayoutCreateInfo);

    VulkanRenderTargetInfo renderTargetInfo(desc.renderTargetDesc);

    auto renderPass = device.GetRenderPassManager().GetOrCreateRenderPass(renderTargetInfo);

    createInfo.setRenderPass(renderPass->GetHandle())
              .setSubpass(0)
              .setLayout(pipelineLayout);

    pipeline = device.GetHandle().createGraphicsPipeline(nullptr, createInfo);
}

static VulkanShader *RHIShaderToVulkanShader(RHIShader *shader)
{
    switch (shader->GetShaderType())
    {
        using enum ShaderType;
    case Vertex: return static_cast<VulkanVertexShader *>(static_cast<RHIVertexShader *>(shader));
    case Fragment: return static_cast<VulkanFragmentShader *>(static_cast<RHIFragmentShader *>(shader));
    case Compute: return static_cast<VulkanComputeShader *>(static_cast<RHIComputeShader *>(shader));
    default: { Log::Error("Unsupported Vulkan shader stage"); return nullptr; }
    }
}

VulkanPipelineState::VulkanPipelineState(const std::vector<RHIShader *> &shaders, VulkanPipeline &pipeline, VulkanDevice &device)
    : device(device), pipeline(pipeline), shaders(shaders)
{
    writers.resize(shaders.size());
    currentBufferInfos.resize(shaders.size());
    currentImageInfos.resize(shaders.size());

    // 统计 总的 WriteDescriptorSet 数量
    uint32 totalWrites = 0;
    for (auto shader : shaders)
    {
        totalWrites += shader->GetResourceTable().resourceTypeInfos.size();
    }
    writeInfos.resize(totalWrites);

    std::vector<std::pair<uint32, uint32>> dynamicUniformBufferLocs;

    int32 currentWriteIndex = 0;
    for (auto [set, shader] : std::views::enumerate(shaders))
    {
        auto &SRT = shader->GetResourceTable();
        writeDescriptorContainers.emplace_back(SRT.bufferCount, SRT.imageCount);

        if (currentWriteIndex < totalWrites)  // 若currentWriteIndex为totalWrites + 1，会越界
            writers[set] = &writeInfos[currentWriteIndex];

        // 预先分配空间，大小等于该shader的所有资源数量
        currentBufferInfos[set].resize(SRT.resourceTypeInfos.size());
        currentImageInfos[set].resize(SRT.resourceTypeInfos.size());

        for (auto [binding, resourceTypeInfo] : std::views::enumerate(SRT.resourceTypeInfos))
        {
            vk::WriteDescriptorSet writeInfo;
            writeInfo.setDstBinding(binding)
                     .setDescriptorCount(1);
            // dstSet 在UpdateDescriptorSets时 从cache传入

            switch (resourceTypeInfo.type->GetCategory())
            {
                using enum ShaderReflection::ResourceTypeCategory;
            case UniformBlock:
            {
                vk::DescriptorBufferInfo bufferInfo;
                writeDescriptorContainers.back().bufferInfos.push_back(bufferInfo);

                writeInfo.setDescriptorType(vk::DescriptorType::eUniformBufferDynamic)
                         .setBufferInfo(writeDescriptorContainers.back().bufferInfos.back());

                dynamicUniformBufferLocs.emplace_back(set, binding);

                auto uniformBlock = resourceTypeInfo.type->As<ShaderReflection::UniformBlock>();
                uniformBlockSizes[std::make_pair(set, binding)] = uniformBlock->GetSize();

                break;
            }

            case SampledImage:
            {
                vk::DescriptorImageInfo imageInfo;
                writeDescriptorContainers.back().imageInfos.push_back(imageInfo);

                writeInfo.setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
                         .setImageInfo(writeDescriptorContainers.back().imageInfos.back());
                break;
            }

            case StorageBuffer:
            {
                vk::DescriptorBufferInfo bufferInfo;
                writeDescriptorContainers.back().bufferInfos.push_back(bufferInfo);
                writeInfo.setDescriptorType(vk::DescriptorType::eStorageBuffer)
                         .setBufferInfo(writeDescriptorContainers.back().bufferInfos.back());
                break;
            }

            case StorageImage:
            {
                vk::DescriptorImageInfo imageInfo;
                writeDescriptorContainers.back().imageInfos.push_back(imageInfo);
                writeInfo.setDescriptorType(vk::DescriptorType::eStorageImage)
                         .setImageInfo(writeDescriptorContainers.back().imageInfos.back());
                break;
            }

            default:
                Log::Fatal("Unsupported Vulkan shader resource type");
            }

            writeInfos[currentWriteIndex++] = writeInfo;
        }
    }
    
    std::sort(dynamicUniformBufferLocs.begin(), dynamicUniformBufferLocs.end(), 
        [](std::pair<uint32, uint32> &a, std::pair<uint32, uint32> &b) {
        return a.first < b.first || (a.first == b.first && a.second < b.second);
    });

    dynamicOffsets.resize(dynamicUniformBufferLocs.size());

    for (auto [index, p] : std::views::enumerate(dynamicUniformBufferLocs))
    {
        dynamicOffsetMap[p] = index;
    }
}

void VulkanPipelineState::UpdateDescriptorSets(const std::vector<vk::DescriptorSet> &descriptorSets,
                                               const std::vector<bool> &needsUpdate)
{
    std::vector<vk::WriteDescriptorSet> pendingWrites;
    for (size_t set = 0; set < shaders.size(); set++)
    {
        if (!needsUpdate[set]) continue;
        for (size_t binding = 0; binding < shaders[set]->GetResourceTable().resourceTypeInfos.size(); binding++)
        {
            vk::WriteDescriptorSet write = writers[set][binding];
            write.setDstSet(descriptorSets[set]);
            pendingWrites.push_back(write);
        }
    }

    if (!pendingWrites.empty())
        device.GetHandle().updateDescriptorSets(pendingWrites, nullptr);

    resourceDirty = false;
}


void VulkanPipelineState::BindDescriptorSets(VulkanCommandBuffer &commandBuffer)
{
    std::vector<vk::DescriptorSet> descriptorSets;
    std::vector<bool> needsUpdate;
    for (size_t i = 0; i < shaders.size(); i++)
    {
        auto vkShader = RHIShaderToVulkanShader(shaders[i]);
        const auto &resources = shaders[i]->GetResourceTable().resourceTypeInfos;
        for (size_t binding = 0; binding < resources.size(); ++binding)
        {
            using enum ShaderReflection::ResourceTypeCategory;
            const auto category = resources[binding].type->GetCategory();
            const bool missing = (category == UniformBlock && !currentBufferInfos[i][binding].has_value()) ||
                                 (category == SampledImage && !currentImageInfos[i][binding].has_value()) ||
                                 (category == StorageBuffer && !currentBufferInfos[i][binding].has_value()) ||
                                 (category == StorageImage && !currentImageInfos[i][binding].has_value());
            if (missing)
            {
                Log::Fatal("{}", std::format(
                    "Shader resource '{}' at set {}, binding {} was not bound",
                    resources[binding].name, i, binding));
            }
        }

        VulkanDescriptorSetResult result = device.GetDescriptorManager().GetOrCreateDescriptorSet(
            vkShader,
            currentBufferInfos[i],
            currentImageInfos[i]
        );
        descriptorSets.push_back(result.descriptorSet);
        needsUpdate.push_back(result.needsUpdate);
    }

    if (resourceDirty || std::ranges::any_of(needsUpdate, std::identity{}))
        UpdateDescriptorSets(descriptorSets, needsUpdate);

    commandBuffer.GetHandle().bindDescriptorSets(PipelineTypeToVulkanBindPoint(pipeline.GetPipelineType()),
        pipeline.GetPipelineLayout(), 0, descriptorSets, dynamicOffsets);
}

void VulkanPipelineState::SetDynamicOffset(uint32 set, uint32 binding, uint32 offset)
{
    const auto key = std::make_pair(set, binding);
    const auto dynamicOffset = dynamicOffsetMap.find(key);
    if (dynamicOffset == dynamicOffsetMap.end())
        Log::Fatal("Vulkan dynamic offset targets a non-uniform resource");
    if (set >= currentBufferInfos.size() || binding >= currentBufferInfos[set].size() ||
        !currentBufferInfos[set][binding])
        Log::Fatal("A Vulkan uniform buffer must be bound before setting its dynamic offset");
    const uint32 range = uniformBlockSizes.at(key);
    const VulkanBuffer *buffer = currentBufferInfos[set][binding].value();
    if (offset > buffer->GetDesc().size || range > buffer->GetDesc().size - offset)
        Log::Fatal("Vulkan dynamic uniform offset exceeds its buffer");
    dynamicOffsets[dynamicOffset->second] = offset;
}

void VulkanPipelineState::SetUniformBuffer(uint32 set, uint32 binding, VulkanBuffer *uniformBuffer)
{
    if (!uniformBuffer)
        Log::Fatal("Cannot bind a null Vulkan uniform buffer");
    if (!EnumHasAnyFlags(uniformBuffer->GetDesc().usages, BufferUsageFlags::UniformBuffer))
        Log::Fatal("Vulkan shader uniform binding requires a uniform buffer");

    uint32 range = uniformBlockSizes.at(std::make_pair(set, binding));

    if (range > uniformBuffer->GetDesc().size)
        Log::Fatal("Vulkan uniform block exceeds its bound buffer");
    auto oldBufferInfo = const_cast<vk::DescriptorBufferInfo*>(writers.at(set)[binding].pBufferInfo);

    if (oldBufferInfo->buffer != *uniformBuffer->GetBuffer())
    {
        oldBufferInfo->setBuffer(uniformBuffer->GetBuffer())
                      .setOffset(0)
                      .setRange(range);

        currentBufferInfos[set][binding] = uniformBuffer;

        resourceDirty = true;
    }
    currentBufferInfos[set][binding] = uniformBuffer;
}

void VulkanPipelineState::SetTexture(uint32 set, uint32 binding, VulkanTextureBase *texture)
{
    if (!texture)
        Log::Fatal("Cannot bind a null Vulkan texture");
    if (!EnumHasAnyFlags(texture->GetDesc().usages, ImageUsageFlags::Sampled))
        Log::Fatal("Vulkan shader texture binding requires a sampled texture");

    auto oldImageInfo = const_cast<vk::DescriptorImageInfo*>(writers.at(set)[binding].pImageInfo);

    if (oldImageInfo->imageView != *texture->GetImageView() ||
        oldImageInfo->sampler != *texture->GetSampler())
    {
        oldImageInfo->setImageLayout(vk::ImageLayout::eShaderReadOnlyOptimal)
                     .setImageView(texture->GetImageView())
                     .setSampler(texture->GetSampler());

        currentImageInfos[set][binding] = texture;

        resourceDirty = true;
    }
    currentImageInfos[set][binding] = texture;
}

void VulkanPipelineState::SetStorageBuffer(uint32 set, uint32 binding, VulkanBuffer *buffer)
{
    if (!buffer || !EnumHasAnyFlags(buffer->GetDesc().usages, BufferUsageFlags::StorageBuffer))
        Log::Fatal("Vulkan storage binding requires a storage buffer");
    auto *info = const_cast<vk::DescriptorBufferInfo *>(writers.at(set)[binding].pBufferInfo);
    if (info->buffer != *buffer->GetBuffer())
    {
        info->setBuffer(buffer->GetBuffer()).setOffset(0).setRange(buffer->GetSize());
        resourceDirty = true;
    }
    currentBufferInfos[set][binding] = buffer;
}

void VulkanPipelineState::SetStorageTexture(uint32 set, uint32 binding, VulkanTextureBase *texture)
{
    if (!texture || !EnumHasAnyFlags(texture->GetDesc().usages, ImageUsageFlags::Storage))
        Log::Fatal("Vulkan storage-image binding requires a storage texture");
    auto *info = const_cast<vk::DescriptorImageInfo *>(writers.at(set)[binding].pImageInfo);
    if (info->imageView != *texture->GetImageView() || info->imageLayout != vk::ImageLayout::eGeneral)
    {
        info->setImageLayout(vk::ImageLayout::eGeneral)
            .setImageView(texture->GetImageView())
            .setSampler(nullptr);
        resourceDirty = true;
    }
    currentImageInfos[set][binding] = texture;
}

void VulkanPipelineState::ClearResources()
{
    for (auto &bufferInfos : currentBufferInfos)
        std::ranges::fill(bufferInfos, std::nullopt);
    for (auto &imageInfos : currentImageInfos)
        std::ranges::fill(imageInfos, std::nullopt);
    std::ranges::fill(dynamicOffsets, 0u);
    resourceDirty = true;
}

static uint32 ResolveBinding(const RHIGraphicsPipelineDesc &desc, ShaderStage::Stage stage,
                             const std::string &name, ShaderReflection::ResourceTypeCategory category)
{
    if (stage >= desc.shaders.size() || !desc.shaders[stage])
        Log::Fatal("Vulkan shader stage is unavailable");
    const auto &resources = desc.shaders[stage]->GetResourceTable();
    const auto found = resources.resourceNameToBinding.find(name);
    if (found == resources.resourceNameToBinding.end())
        Log::Fatal("{}", "Unknown Vulkan shader resource: " + name);
    const uint32 binding = found->second;
    if (binding >= resources.resourceTypeInfos.size() || !resources.resourceTypeInfos[binding].type ||
        resources.resourceTypeInfos[binding].type->GetCategory() != category)
        Log::Fatal("{}", "Vulkan shader resource has an incompatible type: " + name);
    return binding;
}

void VulkanGraphicsPipeline::SetDynamicOffsetIndex(ShaderStage::Stage stage, const std::string &name, uint32 index) 
{
    const uint32 set = stage;
    const uint32 binding = ResolveBinding(
        desc, stage, name, ShaderReflection::ResourceTypeCategory::UniformBlock);
    const auto &SRT = desc.shaders[stage]->GetResourceTable();
    
    auto uniformBlock = SRT.resourceTypeInfos[binding].type->As<ShaderReflection::UniformBlock>();
    uint32 stride = AlignUp(uniformBlock->GetSize(), device.GetMinUniformBufferOffsetAlignment());
    const uint64 offset64 = static_cast<uint64>(stride) * index;
    if (offset64 > std::numeric_limits<uint32>::max())
        Log::Fatal("Vulkan dynamic uniform offset exceeds the API limit");

    pipelineState->SetDynamicOffset(set, binding, static_cast<uint32>(offset64));
}

void VulkanGraphicsPipeline::SetUniformBuffer(ShaderStage::Stage stage, const std::string &name, RHIBuffer *buffer) 
{
    GlobalRHICmdList->RetainForSubmission(buffer);
    const uint32 set = stage;
    const uint32 binding = ResolveBinding(
        desc, stage, name, ShaderReflection::ResourceTypeCategory::UniformBlock);

    pipelineState->SetUniformBuffer(set, binding, static_cast<VulkanBuffer *>(buffer));
}

void VulkanGraphicsPipeline::SetTexture(ShaderStage::Stage stage, const std::string &name, RHITexture *texture) 
{
    GlobalRHICmdList->RetainForSubmission(texture);
    const uint32 set = stage;
    const uint32 binding = ResolveBinding(
        desc, stage, name, ShaderReflection::ResourceTypeCategory::SampledImage);
    ValidateSampledTextureBinding(desc.shaders[stage]->GetResourceTable().resourceTypeInfos.at(binding).type, texture);

    pipelineState->SetTexture(set, binding, static_cast<VulkanTextureBase *>(texture));
}

namespace
{
uint32 ResolveComputeBinding(const RHIComputePipelineDesc &desc, const std::string &name,
                             ShaderReflection::ResourceTypeCategory category)
{
    if (!desc.shader) Log::Fatal("Vulkan compute pipeline has no shader");
    const auto &resources = desc.shader->GetResourceTable();
    const auto found = resources.resourceNameToBinding.find(name);
    if (found == resources.resourceNameToBinding.end())
        Log::Fatal("{}", "Unknown Vulkan compute resource: " + name);
    const uint32 binding = found->second;
    if (resources.resourceTypeInfos.at(binding).type->GetCategory() != category)
        Log::Fatal("{}", "Vulkan compute resource has an incompatible type: " + name);
    return binding;
}
}

VulkanComputePipeline::VulkanComputePipeline(const RHIComputePipelineDesc &desc, VulkanDevice &device)
    : RHIComputePipeline(desc), VulkanPipeline(PipelineType::Compute)
{
    if (!desc.shader) Log::Fatal("Vulkan compute pipeline requires a compute shader");
    auto *shader = static_cast<VulkanComputeShader *>(desc.shader);
    pipelineState = CreateScope<VulkanPipelineState>(std::vector<RHIShader *>{shader}, *this, device);

    auto &layout = device.GetDescriptorManager().GetOrCreateDescriptorSetLayout(shader);
    vk::PipelineLayoutCreateInfo layoutInfo;
    layoutInfo.setSetLayouts(*layout);
    pipelineLayout = device.GetHandle().createPipelineLayout(layoutInfo);

    vk::PipelineShaderStageCreateInfo stage;
    stage.setStage(vk::ShaderStageFlagBits::eCompute)
         .setModule(shader->GetShaderModule())
         .setPName("main");
    vk::ComputePipelineCreateInfo createInfo;
    createInfo.setStage(stage).setLayout(pipelineLayout);
    pipeline = device.GetHandle().createComputePipeline(nullptr, createInfo);
}

void VulkanComputePipeline::SetUniformBuffer(const std::string &name, RHIBuffer *buffer)
{
    GlobalRHICmdList->RetainForSubmission(buffer);
    VulkanPipeline::SetUniformBuffer(
        0, ResolveComputeBinding(desc, name, ShaderReflection::ResourceTypeCategory::UniformBlock),
        static_cast<VulkanBuffer *>(buffer));
}

void VulkanComputePipeline::SetStorageBuffer(const std::string &name, RHIBuffer *buffer)
{
    GlobalRHICmdList->RetainForSubmission(buffer);
    VulkanPipeline::SetStorageBuffer(
        0, ResolveComputeBinding(desc, name, ShaderReflection::ResourceTypeCategory::StorageBuffer),
        static_cast<VulkanBuffer *>(buffer));
}

void VulkanComputePipeline::SetTexture(const std::string &name, RHITexture *texture)
{
    GlobalRHICmdList->RetainForSubmission(texture);
    const auto binding = ResolveComputeBinding(desc, name, ShaderReflection::ResourceTypeCategory::SampledImage);
    ValidateSampledTextureBinding(desc.shader->GetResourceTable().resourceTypeInfos.at(binding).type, texture);
    VulkanPipeline::SetTexture(
        0, binding,
        static_cast<VulkanTextureBase *>(texture));
}

void VulkanComputePipeline::SetStorageTexture(const std::string &name, RHITexture *texture)
{
    GlobalRHICmdList->RetainForSubmission(texture);
    VulkanPipeline::SetStorageTexture(
        0, ResolveComputeBinding(desc, name, ShaderReflection::ResourceTypeCategory::StorageImage),
        static_cast<VulkanTextureBase *>(texture));
}

}
