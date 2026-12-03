#include "Function/RHI/RHICommandList.h"
#include "Function/RHI/RHI.h"

namespace Zafkiel 
{

RHISubmitResult RHICommandListImmediate::Submit()
{
    auto result = graphicsContext->Submit();
    if (!pendingReleases.empty())
    {
        if (result.submission)
            retainedBatches.push_back({result.submission, MoveTemp(pendingReleases)});
        else
        {
            // Vulkan 在尚未提交任何 GPU 任务时，空提交不会产生提交标识。
            if (rhi.GetLastSubmittedSubmission()) Log::Fatal("Submission returned an invalid retirement token");
            for (auto &release : pendingReleases) release();
        }
        pendingReleases.clear();
    }
    pendingRetainedResources.clear();
    CollectCompletedResources();
    return result;
}

void RHICommandListImmediate::RetainForSubmission(Ref<RHIResource> resource)
{
    if (resource && pendingRetainedResources.insert(resource.get()).second)
        DeferRelease([resource = MoveTemp(resource)] {});
}

void RHICommandListImmediate::DeferRelease(std::function<void()> release)
{
    if (release) pendingReleases.push_back(MoveTemp(release));
}

void RHICommandListImmediate::CollectCompletedResources()
{
    const auto completed = rhi.GetCompletedSubmission();
    while (!retainedBatches.empty() && retainedBatches.front().submission <= completed)
    {
        for (auto &release : retainedBatches.front().releases) release();
        retainedBatches.pop_front();
    }
}

void RHICommandListImmediate::SubmitAndWaitIdle()
{
    Submit();
    rhi.WaitIdle();
}

Ref<RHIBuffer> RHICommandListImmediate::CreateBuffer(const RHIBufferDesc &desc, const void *data)
{
    if (desc.size == 0)
        Log::Fatal("Cannot create a zero-sized RHI buffer");
    if (desc.usages == BufferUsageFlags::None)
        Log::Fatal("RHI buffer must declare at least one usage");
    const bool isStatic = EnumHasAnyFlags(desc.usages, BufferUsageFlags::Static);
    const bool isDynamic = EnumHasAnyFlags(desc.usages, BufferUsageFlags::Dynamic);
    if (isStatic == isDynamic)
        Log::Fatal("RHI buffer must declare exactly one of Static or Dynamic");
    return GlobalRHI->CreateBuffer(*this, desc, data);
}

Ref<RHITexture> RHICommandListImmediate::CreateTexture(const RHITextureDesc &desc, Buffer data)
{
    if (desc.width == 0 || desc.height == 0)
        Log::Fatal("Cannot create a zero-sized RHI texture");
    if (desc.format == ImageFormat::None)
        Log::Fatal("RHI texture format cannot be None");
    if (desc.usages == ImageUsageFlags::None)
        Log::Fatal("RHI texture must declare at least one usage");
    if (desc.sampleCount == 0 || (desc.sampleCount & (desc.sampleCount - 1)) != 0 || desc.sampleCount > 64)
        Log::Fatal("RHI texture sample count must be a power of two between 1 and 64");
    if (desc.mipLevels == 0 || desc.arrayLayers == 0)
        Log::Fatal("RHI texture must contain at least one mip and array layer");
    const uint32 maxMipLevels = 1u + static_cast<uint32>(std::floor(
        std::log2(static_cast<double>(std::max(desc.width, desc.height)))));
    if (desc.mipLevels > maxMipLevels)
        Log::Fatal("RHI texture mip count exceeds its dimensions");
    if (desc.dimension == TextureDimension::Texture2D && desc.arrayLayers != 1)
        Log::Fatal("A 2D texture must contain exactly one array layer");
    if (desc.dimension == TextureDimension::TextureCube &&
        (desc.arrayLayers < 6 || (desc.arrayLayers % 6) != 0 || desc.width != desc.height))
        Log::Fatal("A cube texture requires square faces and a multiple of six layers");
    if (desc.sampleCount != 1 && (desc.mipLevels != 1 || desc.arrayLayers != 1))
        Log::Fatal("Multisampled texture arrays and mip chains are not exposed yet");
    const bool isDepth = desc.format == ImageFormat::DEPTH24STENCIL8 || desc.format == ImageFormat::DEPTH32F;
    if (isDepth && EnumHasAnyFlags(desc.usages, ImageUsageFlags::ColorAttachment))
        Log::Fatal("A depth texture cannot declare ColorAttachment usage");
    if (!isDepth && EnumHasAnyFlags(desc.usages, ImageUsageFlags::DepthAttachment))
        Log::Fatal("A color texture cannot declare DepthAttachment usage");
    const auto requireUsage = [&](ImageLayout layout, ImageUsageFlags usage, const char *message)
    {
        if (desc.initialState.layout == layout && !EnumHasAnyFlags(desc.usages, usage))
            Log::Fatal("{}", message);
    };
    requireUsage(ImageLayout::ShaderReadOnly, ImageUsageFlags::Sampled,
                 "Shader-read initial state requires Sampled texture usage");
    requireUsage(ImageLayout::General, ImageUsageFlags::Storage,
                 "General initial state requires Storage texture usage");
    requireUsage(ImageLayout::ColorAttachment, ImageUsageFlags::ColorAttachment,
                 "Color-attachment initial state requires ColorAttachment texture usage");
    if ((desc.initialState.layout == ImageLayout::DepthAttachment ||
         desc.initialState.layout == ImageLayout::DepthStencilAttachment ||
         desc.initialState.layout == ImageLayout::DepthStencilReadOnly) &&
        !EnumHasAnyFlags(desc.usages, ImageUsageFlags::DepthAttachment))
        Log::Fatal("Depth initial state requires DepthAttachment texture usage");
    requireUsage(ImageLayout::TransferSource, ImageUsageFlags::CopySource,
                 "Transfer-source initial state requires CopySource texture usage");
    if (desc.initialState.layout == ImageLayout::TransferDestination &&
        !EnumHasAnyFlags(desc.usages, ImageUsageFlags::CopyDestination | ImageUsageFlags::Upload))
        Log::Fatal("Transfer-destination initial state requires a destination texture usage");
    const uint64 expectedSize = static_cast<uint64>(desc.width) * desc.height * ImageFormatToBytes(desc.format);
    if (data && data.Size<uint8>() != expectedSize)
        Log::Fatal("Initial RHI texture data size does not match its description");
    if (data && desc.sampleCount != 1)
        Log::Fatal("Initial data upload to a multisampled texture is unsupported");
    if (data && desc.arrayLayers != 1)
        Log::Fatal("Initial data for texture arrays must be uploaded through per-layer 2D views");
    if (data && isDepth)
        Log::Fatal("Initial data upload to depth/stencil textures is unsupported");
    if (data && !EnumHasAnyFlags(desc.usages, ImageUsageFlags::Upload | ImageUsageFlags::CopyDestination))
        Log::Fatal("Initial texture data requires Upload or CopyDestination usage");
    return GlobalRHI->CreateTexture(*this, desc, data);
}

Ref<RHITexture> RHICommandListImmediate::CreateTextureView(
    RHITexture *texture, const RHITextureViewDesc &viewDesc)
{
    if (!texture) Log::Fatal("Cannot create a view of a null texture");
    const RHITextureSubresourceRange localRange =
        ResolveTextureSubresourceRange(texture->GetDesc(), viewDesc);
    const RHITextureSubresourceRange parentRange = texture->GetSubresourceRange();
    RHITextureViewDesc absoluteView = viewDesc;
    absoluteView.subresources = {
        .baseMipLevel = parentRange.baseMipLevel + localRange.baseMipLevel,
        .mipLevelCount = localRange.mipLevelCount,
        .baseArrayLayer = parentRange.baseArrayLayer + localRange.baseArrayLayer,
        .arrayLayerCount = localRange.arrayLayerCount,
    };
    if (viewDesc.dimension == TextureDimension::TextureCube &&
        (texture->GetOwnerTexture()->GetDesc().dimension != TextureDimension::TextureCube ||
         absoluteView.subresources.baseArrayLayer % 6 != 0))
        Log::Fatal("Cube views require cube-compatible storage and a six-layer-aligned base");
    return GlobalRHI->CreateTextureView(texture->GetOwnerTexture(), absoluteView);
}

void RHICommandListImmediate::WriteBuffer(RHIBuffer *buffer, Buffer data)
{
    if (!buffer) Log::Fatal("Cannot write a null RHI buffer");
    if (!data) Log::Fatal("Cannot write null data to an RHI buffer");
    if (data.Size<uint8>() > buffer->GetSize())
        Log::Fatal("RHI buffer write exceeds the destination size");
    graphicsContext->WriteBuffer(buffer, data);
}

void RHICommandListImmediate::UpdateUniformBuffer(RHIBuffer *uniformBuffer, Buffer data)
{
    if (!uniformBuffer) Log::Fatal("Cannot update a null uniform buffer");
    if (!data) Log::Fatal("Cannot upload null uniform data");
    if (data.Size<uint8>() > uniformBuffer->GetSize())
        Log::Fatal("Uniform buffer update exceeds the destination size");
    graphicsContext->UpdateUniformBuffer(uniformBuffer, data);
}

void RHICommandListImmediate::UpdateTexture2D(RHITexture *texture, const RHITextureUpdateRegion &region, Buffer data)
{
    if (!texture) Log::Fatal("Cannot update a null RHI texture");
    if (texture->GetDesc().dimension != TextureDimension::Texture2D ||
        texture->GetDesc().mipLevels != 1 || texture->GetDesc().arrayLayers != 1)
        Log::Fatal("UpdateTexture2D requires a single-mip 2D texture or texture view");
    if (region.width == 0 || region.height == 0)
        Log::Fatal("RHI texture update region must be non-empty");
    if (!EnumHasAnyFlags(texture->GetDesc().usages,
                         ImageUsageFlags::Upload | ImageUsageFlags::CopyDestination))
        Log::Fatal("RHI texture update requires Upload or CopyDestination usage");
    if (texture->GetFormat() == ImageFormat::DEPTH24STENCIL8 || texture->GetFormat() == ImageFormat::DEPTH32F)
        Log::Fatal("Depth/stencil texture updates are unsupported");
    if (region.x > texture->GetWidth() || region.width > texture->GetWidth() - region.x ||
        region.y > texture->GetHeight() || region.height > texture->GetHeight() - region.y)
        Log::Fatal("RHI texture update region exceeds the destination texture");
    const uint64 expectedSize = static_cast<uint64>(region.width) * region.height *
                                ImageFormatToBytes(texture->GetFormat());
    if (data.Size<uint8>() != expectedSize)
        Log::Fatal("RHI texture update data size does not match its region");
    graphicsContext->UpdateTexture2D(texture, region, data);
}

void RHICommandListImmediate::CopyTextureToBuffer(
    RHITexture *texture, RHIBuffer *buffer, const RHITextureToBufferCopyRegion &region)
{
    if (!texture || !buffer)
        Log::Fatal("Texture-to-buffer copy requires non-null resources");
    if (texture->GetDesc().dimension != TextureDimension::Texture2D ||
        texture->GetDesc().mipLevels != 1 || texture->GetDesc().arrayLayers != 1)
        Log::Fatal("Texture-to-buffer copy requires a single-mip 2D texture or texture view");
    if (region.width == 0 || region.height == 0)
        Log::Fatal("Texture-to-buffer copy region must be non-empty");
    if (!EnumHasAnyFlags(texture->GetDesc().usages, ImageUsageFlags::CopySource))
        Log::Fatal("Texture-to-buffer copy requires CopySource texture usage");
    if (!EnumHasAnyFlags(buffer->GetDesc().usages, BufferUsageFlags::CopyDestination))
        Log::Fatal("Texture-to-buffer copy requires CopyDestination buffer usage");
    if (texture->GetSampleCount() != 1)
        Log::Fatal("Multisampled textures must be resolved before copying to a buffer");
    if (texture->GetFormat() == ImageFormat::DEPTH24STENCIL8 ||
        texture->GetFormat() == ImageFormat::DEPTH32F)
        Log::Fatal("Depth/stencil texture-to-buffer copies are not exposed yet");
    if (region.textureX > texture->GetWidth() || region.width > texture->GetWidth() - region.textureX ||
        region.textureY > texture->GetHeight() || region.height > texture->GetHeight() - region.textureY)
        Log::Fatal("Texture-to-buffer copy region exceeds the source texture");

    const uint64 copySize = static_cast<uint64>(region.width) * region.height *
                            ImageFormatToBytes(texture->GetFormat());
    if (static_cast<uint64>(region.bufferOffset) + copySize > buffer->GetSize())
        Log::Fatal("Texture-to-buffer copy exceeds the destination buffer");
    if ((region.bufferOffset & 3u) != 0)
        Log::Fatal("Texture-to-buffer copy buffer offset must be four-byte aligned");

    graphicsContext->CopyTextureToBuffer(texture, buffer, region);
}

ScopedBuffer RHICommandListImmediate::ReadBuffer(RHIBuffer *buffer, uint32 offset, uint32 size)
{
    if (!buffer) Log::Fatal("Cannot read a null RHI buffer");
    if (size == 0) Log::Fatal("RHI buffer read size must be non-zero");
    if (!EnumHasAnyFlags(buffer->GetDesc().usages, BufferUsageFlags::CPUAccessible) ||
        !EnumHasAnyFlags(buffer->GetDesc().usages, BufferUsageFlags::Dynamic))
        Log::Fatal("RHI buffer read requires CPUAccessible and Dynamic usages");
    if (offset > buffer->GetSize() || size > buffer->GetSize() - offset)
        Log::Fatal("RHI buffer read exceeds the source buffer");
    return graphicsContext->ReadBuffer(buffer, offset, size);
}

void RHICommandListImmediate::ResourceBarrier(const std::vector<RHITextureBarrier> &textureBarriers,
                                              const std::vector<RHIBufferBarrier> &bufferBarriers)
{
    for (const auto &barrier : textureBarriers) RetainForSubmission(barrier.texture);
    for (const auto &barrier : bufferBarriers) RetainForSubmission(barrier.buffer);
    graphicsContext->ResourceBarrier(textureBarriers, bufferBarriers);
}

void RHICommandListImmediate::BeginRenderPass(const RHIRenderPassInfo &renderPassInfo)
{
    for (const auto &attachment : renderPassInfo.colorAttachments) RetainForSubmission(attachment.texture);
    if (renderPassInfo.depthStencilAttachment) RetainForSubmission(renderPassInfo.depthStencilAttachment->texture);
    graphicsContext->BeginRenderPass(renderPassInfo);
}

void RHICommandListImmediate::EndRenderPass()
{
    graphicsContext->EndRenderPass();
}

void RHICommandListImmediate::BindGraphicsPipeline(RHIGraphicsPipeline *pipeline)
{
    RetainForSubmission(pipeline);
    graphicsContext->BindGraphicsPipeline(pipeline);
}

void RHICommandListImmediate::BindComputePipeline(RHIComputePipeline *pipeline)
{
    if (!pipeline) Log::Fatal("Cannot bind a null compute pipeline");
    RetainForSubmission(pipeline);
    graphicsContext->BindComputePipeline(pipeline);
}

void RHICommandListImmediate::DrawIndexed(RHIBuffer *vertexBuffer, RHIBuffer *indexBuffer, uint32 indexCount)
{
    RetainForSubmission(vertexBuffer);
    RetainForSubmission(indexBuffer);
    graphicsContext->DrawIndexed(vertexBuffer, indexBuffer, indexCount);
}

void RHICommandListImmediate::Dispatch(uint32 groupCountX, uint32 groupCountY, uint32 groupCountZ)
{
    if (groupCountX == 0 || groupCountY == 0 || groupCountZ == 0)
        Log::Fatal("Compute dispatch group counts must be non-zero");
    graphicsContext->Dispatch(groupCountX, groupCountY, groupCountZ);
}

void RHICommandListImmediate::SetStaticUniformBuffer(const std::string &name, RHIBuffer *uniformBuffer)
{
    RetainForSubmission(uniformBuffer);
    graphicsContext->SetStaticUniformBuffer(name, uniformBuffer);
}

void RHICommandListImmediate::SetScissorRect(const RHIScissorRect &rect)
{
    graphicsContext->SetScissorRect(rect);
}

void RHICommandListImmediate::Present(RHIViewport *viewport)
{
    graphicsContext->Present(viewport);
}
  
void RHICommandListImmediate::FinalizeContext()
{
    graphicsContext->Finalize();
}

}
