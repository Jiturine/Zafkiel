#include "Function/RHI/Backends/Vulkan/VulkanCommandList.h"
#include "Function/RHI/Backends/Vulkan/VulkanQueue.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Function/RHI/Backends/Vulkan/VulkanRenderPass.h"
#include "Function/RHI/Backends/Vulkan/VulkanPipeline.h"
#include "Function/RHI/Backends/Vulkan/VulkanBuffer.h"
#include "Function/RHI/Backends/Vulkan/VulkanViewport.h"
#include "Function/RHI/Backends/Vulkan/VulkanTexture.h"

namespace Zafkiel
{

VulkanCommandContext::VulkanCommandContext(VulkanQueue &queue, VulkanDevice &device)
    : queue(queue), device(device),
      commandPool(queue.AcquireCommandPool())
{
    
}

VulkanPayload *VulkanCommandContext::GetPayload(VulkanPayloadPhase phase)
{
    if (payloads.size() == 0 || phase < currentPhase)
    {
        NewPayload();
    }

    currentPhase = phase;
    return payloads.back().get();
}

void VulkanCommandContext::NewPayload()
{
    EndPayload();
    payloads.push_back(CreateScope<VulkanPayload>());
    currentPhase = VulkanPayloadPhase::Wait;
}

void VulkanCommandContext::EndPayload()
{
    if (payloads.size() > 0)
    {
        auto payload = payloads.back().get();
        if (payload->commandBuffers.size() > 0)
        {
            auto commandBuffer = payload->commandBuffers.back();
            if (!commandBuffer->HasEnded())
            {
                if (!commandBuffer->IsOutsideRenderPass())
                    Log::Fatal("Cannot submit a Vulkan command buffer while a render pass is active");
                commandBuffer->End();
            }
        }
    }
}

VulkanCommandBuffer *VulkanCommandContext::GetCommandBuffer()
{
    auto payload = GetPayload(VulkanPayloadPhase::Execute);

    if (payload->commandBuffers.size() == 0)
    {
        PrepareNewCommandBuffer(payload);
    }

    return payload->commandBuffers.back();
}

void VulkanCommandContext::PrepareNewCommandBuffer(VulkanPayload *payload)
{
	VulkanCommandBuffer *newCommandBuffer = nullptr;
	const RHISubmissionId completedSubmission = queue.GetCompletedSubmission();

	for (uint32 i = 0; i < commandPool->commandBuffers.size(); i++)
	{
		VulkanCommandBuffer *cmdBuffer = commandPool->commandBuffers[i].get();
		if (cmdBuffer->TryRecycle(completedSubmission))
		{
			newCommandBuffer = cmdBuffer;
			break;
		}
	}

	if (!newCommandBuffer)
	{
		newCommandBuffer = commandPool->CreateCommandBuffer();
	}

	payload->commandBuffers.push_back(newCommandBuffer);

    newCommandBuffer->Begin();
}

vk::PipelineStageFlags RHIPipelineStageToVulkanType(RHIPipelineStage stages)
{
    vk::PipelineStageFlags result;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::TopOfPipeline)) result |= vk::PipelineStageFlagBits::eTopOfPipe;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::DrawIndirect)) result |= vk::PipelineStageFlagBits::eDrawIndirect;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::VertexInput)) result |= vk::PipelineStageFlagBits::eVertexInput;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::VertexShader)) result |= vk::PipelineStageFlagBits::eVertexShader;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::FragmentShader)) result |= vk::PipelineStageFlagBits::eFragmentShader;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::EarlyFragmentTests)) result |= vk::PipelineStageFlagBits::eEarlyFragmentTests;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::LateFragmentTests)) result |= vk::PipelineStageFlagBits::eLateFragmentTests;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::ColorAttachmentOutput)) result |= vk::PipelineStageFlagBits::eColorAttachmentOutput;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::ComputeShader)) result |= vk::PipelineStageFlagBits::eComputeShader;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::Transfer)) result |= vk::PipelineStageFlagBits::eTransfer;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::BottomOfPipeline)) result |= vk::PipelineStageFlagBits::eBottomOfPipe;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::Host)) result |= vk::PipelineStageFlagBits::eHost;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::AllGraphics)) result |= vk::PipelineStageFlagBits::eAllGraphics;
    if (EnumHasAnyFlags(stages, RHIPipelineStage::AllCommands)) result |= vk::PipelineStageFlagBits::eAllCommands;
    return result;
}

vk::AccessFlags RHIAccessFlagsToVulkanType(RHIAccessFlags access)
{
    vk::AccessFlags result;
    if (EnumHasAnyFlags(access, RHIAccessFlags::IndirectCommandRead)) result |= vk::AccessFlagBits::eIndirectCommandRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::IndexRead)) result |= vk::AccessFlagBits::eIndexRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::VertexAttributeRead)) result |= vk::AccessFlagBits::eVertexAttributeRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::UniformRead)) result |= vk::AccessFlagBits::eUniformRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::ShaderRead)) result |= vk::AccessFlagBits::eShaderRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::ShaderWrite)) result |= vk::AccessFlagBits::eShaderWrite;
    if (EnumHasAnyFlags(access, RHIAccessFlags::ColorAttachmentRead)) result |= vk::AccessFlagBits::eColorAttachmentRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::ColorAttachmentWrite)) result |= vk::AccessFlagBits::eColorAttachmentWrite;
    if (EnumHasAnyFlags(access, RHIAccessFlags::DepthStencilAttachmentRead)) result |= vk::AccessFlagBits::eDepthStencilAttachmentRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::DepthStencilAttachmentWrite)) result |= vk::AccessFlagBits::eDepthStencilAttachmentWrite;
    if (EnumHasAnyFlags(access, RHIAccessFlags::TransferRead)) result |= vk::AccessFlagBits::eTransferRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::TransferWrite)) result |= vk::AccessFlagBits::eTransferWrite;
    if (EnumHasAnyFlags(access, RHIAccessFlags::HostRead)) result |= vk::AccessFlagBits::eHostRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::HostWrite)) result |= vk::AccessFlagBits::eHostWrite;
    if (EnumHasAnyFlags(access, RHIAccessFlags::MemoryRead)) result |= vk::AccessFlagBits::eMemoryRead;
    if (EnumHasAnyFlags(access, RHIAccessFlags::MemoryWrite)) result |= vk::AccessFlagBits::eMemoryWrite;
    return result;
}

void VulkanGraphicsContext::WriteBuffer(RHIBuffer *buffer, Buffer data) 
{
    static_cast<VulkanBuffer *>(buffer)->Write(*GlobalRHICmdList.get(), data);
}

void VulkanGraphicsContext::UpdateUniformBuffer(RHIBuffer *uniformBuffer, Buffer data) 
{
    auto vkUniformBuffer = static_cast<VulkanBuffer *>(uniformBuffer);

    vkUniformBuffer->Write(*GlobalRHICmdList.get(), data);
}

void VulkanGraphicsContext::UpdateTexture2D(RHITexture *texture, const RHITextureUpdateRegion &region, Buffer data)
{
    auto *vulkanTexture = static_cast<VulkanTextureBase *>(texture);
    const RHITextureSubresourceRange viewRange = texture->GetSubresourceRange();
    ResourceBarrier({RHITextureBarrier{texture, texture->GetDesc().initialState, RHITextureState::TransferDestination()}}, {});

    InternalVulkanBufferDesc stagingDesc{
        .size = data.Size<uint8>(),
        .usage = vk::BufferUsageFlagBits::eTransferSrc,
        .property = vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent,
    };
    auto stagingBuffer = CreateScope<InternalVulkanBuffer>(stagingDesc, device);
    void *mapped = stagingBuffer->memory.mapMemory(0, data.Size<uint8>());
    memcpy(mapped, data.Data<uint8>(), data.Size<uint8>());
    stagingBuffer->memory.unmapMemory();

    vk::ImageSubresourceLayers subresource;
    subresource.setAspectMask(ImageFormatToVulkanImageAspect(texture->GetFormat()))
               .setBaseArrayLayer(viewRange.baseArrayLayer)
               .setMipLevel(viewRange.baseMipLevel)
               .setLayerCount(1);
    vk::BufferImageCopy copyRegion;
    copyRegion.setBufferOffset(0)
              .setBufferRowLength(0)
              .setBufferImageHeight(0)
              .setImageSubresource(subresource)
              .setImageOffset({static_cast<int32>(region.x), static_cast<int32>(region.y), 0})
              .setImageExtent({region.width, region.height, 1});
    GetCommandBuffer()->GetHandle().copyBufferToImage(
        stagingBuffer->buffer,
        vulkanTexture->GetLowLevelImage(),
        vk::ImageLayout::eTransferDstOptimal,
        copyRegion);

    ResourceBarrier({RHITextureBarrier{texture, RHITextureState::TransferDestination(), texture->GetDesc().initialState}}, {});

    GlobalRHICmdList->SubmitAndWaitIdle();
}

void VulkanGraphicsContext::CopyTextureToBuffer(
    RHITexture *texture, RHIBuffer *buffer, const RHITextureToBufferCopyRegion &region)
{
    if (currentFrameBuffer)
        Log::Fatal("Vulkan texture-to-buffer copy cannot execute inside a render pass");

    auto *vulkanTexture = static_cast<VulkanTextureBase *>(texture);
    auto *vulkanBuffer = static_cast<VulkanBuffer *>(buffer);
    const RHITextureSubresourceRange viewRange = texture->GetSubresourceRange();

    vk::ImageSubresourceLayers subresource;
    subresource.setAspectMask(ImageFormatToVulkanImageAspect(texture->GetFormat()))
               .setMipLevel(viewRange.baseMipLevel)
               .setBaseArrayLayer(viewRange.baseArrayLayer)
               .setLayerCount(1);

    vk::BufferImageCopy copyRegion;
    copyRegion.setBufferOffset(region.bufferOffset)
              .setBufferRowLength(0)
              .setBufferImageHeight(0)
              .setImageSubresource(subresource)
              .setImageOffset({static_cast<int32>(region.textureX),
                               static_cast<int32>(region.textureY), 0})
              .setImageExtent({region.width, region.height, 1});

    GetCommandBuffer()->GetHandle().copyImageToBuffer(
        vulkanTexture->GetLowLevelImage(), vk::ImageLayout::eTransferSrcOptimal,
        *vulkanBuffer->GetBuffer(), copyRegion);
}

ScopedBuffer VulkanGraphicsContext::ReadBuffer(RHIBuffer *buffer, uint32 offset, uint32 size)
{
    if (currentFrameBuffer)
        Log::Fatal("Vulkan buffer read cannot execute inside a render pass");
    return static_cast<VulkanBuffer *>(buffer)->Read(offset, size);
}

void VulkanGraphicsContext::ResourceBarrier(const std::vector<RHITextureBarrier> &textureBarriers,
                                            const std::vector<RHIBufferBarrier> &bufferBarriers)
{
    if (textureBarriers.empty() && bufferBarriers.empty())
        return;

    std::vector<vk::ImageMemoryBarrier> imageBarriers;
    std::vector<vk::BufferMemoryBarrier> vkBufferBarriers;
    vk::PipelineStageFlags sourceStages;
    vk::PipelineStageFlags destinationStages;

    imageBarriers.reserve(textureBarriers.size());
    for (const RHITextureBarrier &barrier : textureBarriers)
    {
        if (!barrier.texture) Log::Fatal("Vulkan texture barrier requires a texture");
        auto *texture = static_cast<VulkanTextureBase *>(barrier.texture);
        const RHITextureSubresourceRange viewRange = texture->GetSubresourceRange();
        const uint32 mipCount = barrier.subresources.mipLevelCount == RHITextureSubresourceRange::AllRemaining
            ? texture->GetDesc().mipLevels - barrier.subresources.baseMipLevel
            : barrier.subresources.mipLevelCount;
        const uint32 layerCount = barrier.subresources.arrayLayerCount == RHITextureSubresourceRange::AllRemaining
            ? texture->GetDesc().arrayLayers - barrier.subresources.baseArrayLayer
            : barrier.subresources.arrayLayerCount;

        vk::ImageSubresourceRange range;
        range.setBaseMipLevel(viewRange.baseMipLevel + barrier.subresources.baseMipLevel)
             .setLevelCount(mipCount)
             .setBaseArrayLayer(viewRange.baseArrayLayer + barrier.subresources.baseArrayLayer)
             .setLayerCount(layerCount)
             .setAspectMask(ImageFormatToVulkanImageAspect(texture->GetFormat()));

        vk::ImageMemoryBarrier vkBarrier;
        vkBarrier.setImage(texture->GetLowLevelImage())
                 .setSrcAccessMask(RHIAccessFlagsToVulkanType(barrier.before.access))
                 .setDstAccessMask(RHIAccessFlagsToVulkanType(barrier.after.access))
                 .setOldLayout(ImageLayoutToVulkanType(barrier.before.layout))
                 .setNewLayout(ImageLayoutToVulkanType(barrier.after.layout))
                 .setSrcQueueFamilyIndex(vk::QueueFamilyIgnored)
                 .setDstQueueFamilyIndex(vk::QueueFamilyIgnored)
                 .setSubresourceRange(range);
        imageBarriers.push_back(vkBarrier);
        sourceStages |= RHIPipelineStageToVulkanType(barrier.before.stages);
        destinationStages |= RHIPipelineStageToVulkanType(barrier.after.stages);
    }

    vkBufferBarriers.reserve(bufferBarriers.size());
    for (const RHIBufferBarrier &barrier : bufferBarriers)
    {
        if (!barrier.buffer) Log::Fatal("Vulkan buffer barrier requires a buffer");
        auto *buffer = static_cast<VulkanBuffer *>(barrier.buffer);
        vk::BufferMemoryBarrier vkBarrier;
        vkBarrier.setBuffer(*buffer->GetBuffer())
                 .setOffset(0)
                 .setSize(buffer->GetSize())
                 .setSrcAccessMask(RHIAccessFlagsToVulkanType(barrier.before.access))
                 .setDstAccessMask(RHIAccessFlagsToVulkanType(barrier.after.access))
                 .setSrcQueueFamilyIndex(vk::QueueFamilyIgnored)
                 .setDstQueueFamilyIndex(vk::QueueFamilyIgnored);
        vkBufferBarriers.push_back(vkBarrier);
        sourceStages |= RHIPipelineStageToVulkanType(barrier.before.stages);
        destinationStages |= RHIPipelineStageToVulkanType(barrier.after.stages);
    }

    if (!sourceStages || !destinationStages)
        Log::Fatal("Vulkan resource barrier stages cannot be empty");
    GetCommandBuffer()->GetHandle().pipelineBarrier(
        sourceStages, destinationStages, {}, {}, vkBufferBarriers, imageBarriers);
}

void VulkanGraphicsContext::BeginRenderPass(const RHIRenderPassInfo &renderPassInfo) 
{
    if (currentFrameBuffer)
        Log::Fatal("Cannot begin a Vulkan render pass while another pass is active");
    vk::RenderPassBeginInfo beginInfo;
    std::vector<vk::ClearValue> clearValues;
    for (auto colorAttachmentInfo : renderPassInfo.colorAttachments)
    {
        clearValues.push_back(ClearValueToVulkanType(colorAttachmentInfo.clearValue, AttachmentType::Color, colorAttachmentInfo.texture->GetFormat()));
    }
    if (renderPassInfo.depthStencilAttachment.has_value())
    {
        clearValues.push_back(ClearValueToVulkanType(renderPassInfo.depthStencilAttachment.value().clearValue, AttachmentType::DepthStencil, renderPassInfo.depthStencilAttachment.value().texture->GetFormat()));
    }
    
    VulkanRenderTargetInfo renderTargetInfo(renderPassInfo);
    auto renderPass = device.GetRenderPassManager().GetOrCreateRenderPass(renderTargetInfo);
    auto frameBuffer = device.GetRenderPassManager().GetOrCreateFrameBuffer(renderTargetInfo, renderPassInfo, *renderPass);

    beginInfo.setRenderPass(renderPass->GetHandle())
             .setRenderArea(vk::Rect2D{{0,0}, {frameBuffer->GetWidth(), frameBuffer->GetHeight()}})
             .setFramebuffer(*frameBuffer->GetHandle())
             .setClearValues(clearValues);
    
    for (auto colorAttachment : renderPassInfo.colorAttachments)
    {
        const RHITextureState attachmentState = RHITextureState::ColorAttachmentWrite();
        if (colorAttachment.initialState != attachmentState)
        {
            ResourceBarrier({RHITextureBarrier{
                colorAttachment.texture, colorAttachment.initialState, attachmentState}}, {});
        }
    }
    if (renderPassInfo.depthStencilAttachment.has_value() &&
        renderPassInfo.depthStencilAttachment.value().initialState != RHITextureState::DepthStencilWrite())
    {
        const auto &attachment = renderPassInfo.depthStencilAttachment.value();
        ResourceBarrier({RHITextureBarrier{
            attachment.texture, attachment.initialState, RHITextureState::DepthStencilWrite()}}, {});
    }

    GetCommandBuffer()->BeginRenderPass(beginInfo);

    currentRenderPass = renderPass;
    currentRenderPassInfo = CreateScope<RHIRenderPassInfo>(renderPassInfo);
    currentFrameBuffer = frameBuffer;

    vk::Viewport viewport;
    viewport.setX(0.0f).setY(0.0f)
            .setWidth(frameBuffer->GetWidth())
            .setHeight(frameBuffer->GetHeight())
            .setMinDepth(0.0f)
            .setMaxDepth(1.0f);
    GetCommandBuffer()->GetHandle().setViewport(0, viewport);

    SetScissorRect({0, 0, frameBuffer->GetWidth(), frameBuffer->GetHeight()});
}

void VulkanGraphicsContext::BindGraphicsPipeline(RHIGraphicsPipeline *pipeline)
{
    if (!currentFrameBuffer)
        Log::Fatal("A Vulkan graphics pipeline must be bound inside a render pass");
    if (!pipeline) Log::Fatal("Cannot bind a null Vulkan graphics pipeline");
    auto vkPipeline = static_cast<VulkanGraphicsPipeline *>(pipeline);

    currentGraphicsPipeline = vkPipeline;
    currentComputePipeline = nullptr;

    auto cmdBuf = GetCommandBuffer();

    cmdBuf->GetHandle().bindPipeline(vk::PipelineBindPoint::eGraphics, *vkPipeline->GetHandle());

    ApplyStaticUniformBuffers(pipeline->GetShaders()[ShaderStage::Vertex]);
    ApplyStaticUniformBuffers(pipeline->GetShaders()[ShaderStage::Fragment]);
}

void VulkanGraphicsContext::BindComputePipeline(RHIComputePipeline *pipeline)
{
    if (currentFrameBuffer)
        Log::Fatal("A Vulkan compute pipeline cannot be bound inside a render pass");
    if (!pipeline) Log::Fatal("Cannot bind a null Vulkan compute pipeline");
    currentComputePipeline = static_cast<VulkanComputePipeline *>(pipeline);
    currentGraphicsPipeline = nullptr;
    GetCommandBuffer()->GetHandle().bindPipeline(
        vk::PipelineBindPoint::eCompute, *currentComputePipeline->GetHandle());
}

void VulkanGraphicsContext::Dispatch(uint32 groupCountX, uint32 groupCountY, uint32 groupCountZ)
{
    if (currentFrameBuffer || !currentComputePipeline)
        Log::Fatal("Vulkan Dispatch requires a compute pipeline outside a render pass");
    VulkanCommandBuffer *commandBuffer = GetCommandBuffer();
    currentComputePipeline->BindDescriptorSets(*commandBuffer);
    commandBuffer->GetHandle().dispatch(groupCountX, groupCountY, groupCountZ);
}

void VulkanGraphicsContext::SetScissorRect(const RHIScissorRect &rect)
{
    if (!currentFrameBuffer)
        Log::Fatal("Vulkan scissor requires an active render pass");
    if (rect.x < 0 || rect.y < 0 ||
        static_cast<uint64>(rect.x) + rect.width > currentFrameBuffer->GetWidth() ||
        static_cast<uint64>(rect.y) + rect.height > currentFrameBuffer->GetHeight())
        Log::Fatal("Vulkan scissor exceeds the current framebuffer");
    vk::Rect2D scissor;
    scissor.setOffset({rect.x, rect.y}).setExtent({rect.width, rect.height});
    GetCommandBuffer()->GetHandle().setScissor(0, scissor);
}

void VulkanGraphicsContext::ApplyStaticUniformBuffers(RHIShader *shader)
{
    for (auto staticUniformBufferName : shader->GetResourceTable().staticUniformBuffers)
    {
        const auto found = staticUniformBuffers.find(staticUniformBufferName);
        if (found == staticUniformBuffers.end() || !found->second)
            Log::Fatal("{}", "Missing static Vulkan uniform buffer: " + staticUniformBufferName);
        currentGraphicsPipeline->SetUniformBuffer(shader->GetShaderStage(), staticUniformBufferName, found->second);
    }
}

void VulkanGraphicsContext::EndRenderPass()
{
    if (!currentFrameBuffer)
        Log::Fatal("Cannot end a Vulkan render pass when none is active");
    GetCommandBuffer()->EndRenderPass();

    for (auto colorAttachment : currentRenderPassInfo->colorAttachments)
    {
        const RHITextureState attachmentState = RHITextureState::ColorAttachmentWrite();
        if (colorAttachment.finalState != attachmentState)
        {
            ResourceBarrier({RHITextureBarrier{
                colorAttachment.texture, attachmentState, colorAttachment.finalState}}, {});
        }
    }
    if (currentRenderPassInfo->depthStencilAttachment.has_value() &&
        currentRenderPassInfo->depthStencilAttachment.value().finalState != RHITextureState::DepthStencilWrite())
    {
        const auto &attachment = currentRenderPassInfo->depthStencilAttachment.value();
        ResourceBarrier({RHITextureBarrier{
            attachment.texture, RHITextureState::DepthStencilWrite(), attachment.finalState}}, {});
    }

    currentRenderPass = nullptr;
    currentRenderPassInfo = nullptr;
    currentFrameBuffer = nullptr;
    currentGraphicsPipeline = nullptr;
}

void VulkanGraphicsContext::DrawIndexed(RHIBuffer *vertexBuffer, RHIBuffer *indexBuffer, uint32 indexCount)
{
    if (!currentFrameBuffer || !currentGraphicsPipeline)
        Log::Fatal("Vulkan DrawIndexed requires an active render pass and graphics pipeline");
    if (!vertexBuffer || !indexBuffer)
        Log::Fatal("Vulkan DrawIndexed requires non-null vertex and index buffers");
    if (!EnumHasAnyFlags(vertexBuffer->GetDesc().usages, BufferUsageFlags::VertexBuffer) ||
        !EnumHasAnyFlags(indexBuffer->GetDesc().usages, BufferUsageFlags::IndexBuffer))
        Log::Fatal("Vulkan DrawIndexed received buffers with incompatible usages");
    if (indexCount != 0 && static_cast<uint64>(indexCount) * sizeof(uint32) > indexBuffer->GetSize())
        Log::Fatal("Vulkan DrawIndexed index count exceeds the index buffer");
    auto cmdBuf = GetCommandBuffer();
    currentGraphicsPipeline->BindDescriptorSets(*cmdBuf);

    auto vkVertexBuffer = static_cast<VulkanBuffer *>(vertexBuffer);
    auto vkIndexBuffer = static_cast<VulkanBuffer *>(indexBuffer);

    cmdBuf->GetHandle().bindVertexBuffers(0, *vkVertexBuffer->GetBuffer(), vk::DeviceSize{0});
    cmdBuf->GetHandle().bindIndexBuffer(vkIndexBuffer->GetBuffer(), vk::DeviceSize{0}, vk::IndexType::eUint32);

    if (indexCount == 0)
        cmdBuf->GetHandle().drawIndexed(vkIndexBuffer->GetSize() / sizeof(uint32), 1, 0, 0, 0);
    else
        cmdBuf->GetHandle().drawIndexed(indexCount, 1, 0, 0, 0);
}

void VulkanGraphicsContext::SetStaticUniformBuffer(const std::string &name, RHIBuffer *uniformBuffer) 
{
    staticUniformBuffers[name] = uniformBuffer;
}

void VulkanGraphicsContext::Present(RHIViewport *viewport) 
{
    auto vkViewport = static_cast<VulkanViewport *>(viewport);

    vkViewport->GetSwapchain()->Present();
}

void VulkanGraphicsContext::Finalize()
{
    EndPayload();
}

RHISubmitResult VulkanGraphicsContext::Submit()
{
    if (currentFrameBuffer)
        Log::Fatal("Cannot submit Vulkan commands while a render pass is active");
    EndPayload();
    for (auto &payload : payloads)
    {
        queue.EnqueuePayload(MoveTemp(payload));
    }
    payloads.clear();
    const RHISubmitResult result = queue.SubmitPayloads();
    device.NotifySubmitted(result.submission);
    return result;
}

}
