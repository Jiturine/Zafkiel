#include "Function/RHI/Backends/Vulkan/VulkanRenderPass.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Function/RHI/Backends/Vulkan/VulkanTexture.h"
#include "Core/Base/Crc.h"

namespace Zafkiel 
{

namespace
{
void ValidateAttachmentCount(size_t colorCount, bool hasDepth)
{
    const size_t total = colorCount + (hasDepth ? 1 : 0);
    if (total == 0) Log::Fatal("A render pass requires at least one attachment");
    if (total > MaxRenderTargets) Log::Fatal("Render pass attachment count exceeds MaxRenderTargets");
}

void ValidateAttachment(RHITexture *texture, uint32 &width, uint32 &height, uint32 &sampleCount)
{
    if (!texture) Log::Fatal("Render pass contains a null attachment");
    if (width == 0)
    {
        width = texture->GetWidth();
        height = texture->GetHeight();
        sampleCount = texture->GetSampleCount();
        return;
    }
    if (texture->GetWidth() != width || texture->GetHeight() != height)
        Log::Fatal("All render pass attachments must have identical dimensions");
    if (texture->GetSampleCount() != sampleCount)
        Log::Fatal("All render pass attachments must have identical sample counts");
}

void ValidateColorAttachment(RHITexture *texture)
{
    if (!EnumHasAnyFlags(texture->GetDesc().usages, ImageUsageFlags::ColorAttachment))
        Log::Fatal("Vulkan color attachment texture lacks ColorAttachment usage");
    if (texture->GetFormat() == ImageFormat::DEPTH24STENCIL8 || texture->GetFormat() == ImageFormat::DEPTH32F)
        Log::Fatal("Vulkan color attachment uses a depth format");
}

void ValidateDepthAttachment(RHITexture *texture)
{
    if (!EnumHasAnyFlags(texture->GetDesc().usages, ImageUsageFlags::DepthAttachment))
        Log::Fatal("Vulkan depth attachment texture lacks DepthAttachment usage");
    if (texture->GetFormat() != ImageFormat::DEPTH24STENCIL8 && texture->GetFormat() != ImageFormat::DEPTH32F)
        Log::Fatal("Vulkan depth attachment uses a color format");
}

vk::AttachmentLoadOp RHILoadOpToVulkanType(RHILoadOp loadOp)
{
    switch (loadOp)
    {
    case RHILoadOp::Load: return vk::AttachmentLoadOp::eLoad;
    case RHILoadOp::Clear: return vk::AttachmentLoadOp::eClear;
    case RHILoadOp::DontCare: return vk::AttachmentLoadOp::eDontCare;
    }
    Log::Fatal("Unknown RHI attachment load operation");
}

vk::AttachmentStoreOp RHIStoreOpToVulkanType(RHIStoreOp storeOp)
{
    switch (storeOp)
    {
    case RHIStoreOp::Store: return vk::AttachmentStoreOp::eStore;
    case RHIStoreOp::DontCare: return vk::AttachmentStoreOp::eDontCare;
    }
    Log::Fatal("Unknown RHI attachment store operation");
}
}

vk::ClearValue ClearValueToVulkanType(ClearValue value, AttachmentType attachType, ImageFormat attachFormat)
{
    vk::ClearValue result;
    if (attachType == AttachmentType::Color)
    {
        switch (attachFormat)
        {
            using enum ImageFormat;
        case R8:
        case R8_sRGB:
            result.setColor(vk::ClearColorValue(std::array<float, 4>{value.floatValue, 0, 0, 0}));
            break;
        case RG8:
        case RG8_sRGB:
            result.setColor(vk::ClearColorValue(std::array<float, 4>{value.vec2Value.x, value.vec2Value.y, 0, 0}));
            break;
        case BGR8:
        case RGB8:
        case RGB8_sRGB:
        case BGR8_sRGB:
        case RGB16F:
        case RGB32F:
            result.setColor(vk::ClearColorValue(std::array<float, 4>{value.vec3Value.x, value.vec3Value.y, value.vec3Value.z, 0}));
            break;
        case BGRA8:
        case RGBA8:
        case RGBA8_sRGB:
        case BGRA8_sRGB:
        case RGBA16F:
        case RGBA32F:
            result.setColor(vk::ClearColorValue(std::array<float, 4>{value.vec4Value.x, value.vec4Value.y, value.vec4Value.z, value.vec4Value.w}));
            break;
        case R32UI:
            result.setColor(vk::ClearColorValue(std::array<uint32, 4>{value.uintValue, 0, 0, 0}));
            break;
        case R32F:
            result.setColor(vk::ClearColorValue(std::array<float, 4>{value.floatValue, 0, 0, 0}));
            break;
        default: Log::Error("Unsupported Vulkan color clear format"); break;
        }
    }
    else if (attachType == AttachmentType::DepthStencil)
    {
        result.setDepthStencil(vk::ClearDepthStencilValue{value.floatValue, value.uintValue});
    }
    else if (attachType == AttachmentType::Depth)
    {
        result.setDepthStencil(vk::ClearDepthStencilValue{value.floatValue, {}});
    }
    else if (attachType == AttachmentType::Stencil)
    {
        result.setDepthStencil(vk::ClearDepthStencilValue{{}, value.uintValue});
    }
    else
    {
        Log::Error("Unknown Vulkan clear value attachment type");
    }
    return result;
}

VulkanRenderTargetInfo::VulkanRenderTargetInfo(const RHIRenderPassInfo &renderPassInfo)
{
    ValidateAttachmentCount(renderPassInfo.colorAttachments.size(), renderPassInfo.depthStencilAttachment.has_value());
    uint32 width = 0, height = 0, validatedSamples = 0;
    for (const auto &attachment : renderPassInfo.colorAttachments)
    {
        ValidateAttachment(attachment.texture, width, height, validatedSamples);
        ValidateColorAttachment(attachment.texture);
    }
    if (renderPassInfo.depthStencilAttachment)
    {
        ValidateAttachment(renderPassInfo.depthStencilAttachment->texture, width, height, validatedSamples);
        ValidateDepthAttachment(renderPassInfo.depthStencilAttachment->texture);
    }

    VulkanRenderPassCompatibleHashStruct compatibleHashStruct;
    VulkanRenderPassFullHashStruct fullHashStruct;

    attachmentCount = renderPassInfo.colorAttachments.size()
                    + (renderPassInfo.depthStencilAttachment.has_value() ? 1 : 0);
    compatibleHashStruct.attachmentCount = attachmentCount;
    fullHashStruct.attachmentCount = attachmentCount;

    if (!renderPassInfo.colorAttachments.empty())
        sampleCount = renderPassInfo.colorAttachments[0].texture->GetSampleCount();
    else if (renderPassInfo.depthStencilAttachment.has_value())
        sampleCount = renderPassInfo.depthStencilAttachment.value().texture->GetSampleCount();
    compatibleHashStruct.sampleCount = sampleCount;
    fullHashStruct.sampleCount = sampleCount;

    for (uint32 i = 0; i < renderPassInfo.colorAttachments.size(); i++)
    {
        ColorAttachmentInfo info
        {
            .format = renderPassInfo.colorAttachments[i].texture->GetFormat(),
            .loadOp = renderPassInfo.colorAttachments[i].loadOp,
            .storeOp = renderPassInfo.colorAttachments[i].storeOp,
        };
        colorAttachmentInfos.push_back(info);

        compatibleHashStruct.formats[i] = renderPassInfo.colorAttachments[i].texture->GetFormat();
        fullHashStruct.formats[i] = renderPassInfo.colorAttachments[i].texture->GetFormat();
        fullHashStruct.loadOps[i] = renderPassInfo.colorAttachments[i].loadOp;
        fullHashStruct.storeOps[i] = renderPassInfo.colorAttachments[i].storeOp;
    }
    if (renderPassInfo.depthStencilAttachment.has_value())
    {
        DepthStencilAttachmentInfo info
        {
            .format = renderPassInfo.depthStencilAttachment.value().texture->GetFormat(),
            .loadOp = renderPassInfo.depthStencilAttachment.value().loadOp,
            .storeOp = renderPassInfo.depthStencilAttachment.value().storeOp,
        };
        depthStencilAttachmentInfo = info;

        uint32 index = renderPassInfo.colorAttachments.size();
        compatibleHashStruct.formats[index] = renderPassInfo.depthStencilAttachment.value().texture->GetFormat();
        fullHashStruct.formats[index] = renderPassInfo.depthStencilAttachment.value().texture->GetFormat();
        fullHashStruct.loadOps[index] = renderPassInfo.depthStencilAttachment.value().loadOp;
        fullHashStruct.storeOps[index] = renderPassInfo.depthStencilAttachment.value().storeOp;
    }
    
    compatibleKey = compatibleHashStruct;
    fullKey = fullHashStruct;
}

VulkanRenderTargetInfo::VulkanRenderTargetInfo(const RenderTargetDesc &renderTargetDesc)
{
    ValidateAttachmentCount(renderTargetDesc.colorAttachmentDescs.size(), renderTargetDesc.depthStencilAttachmentDesc.has_value());
    VulkanRenderPassCompatibleHashStruct compatibleHashStruct;
    VulkanRenderPassFullHashStruct fullHashStruct;

    attachmentCount = renderTargetDesc.colorAttachmentDescs.size()
                    + (renderTargetDesc.depthStencilAttachmentDesc.has_value() ? 1 : 0);
    compatibleHashStruct.attachmentCount = attachmentCount;
    fullHashStruct.attachmentCount = attachmentCount;

    if (!renderTargetDesc.colorAttachmentDescs.empty())
        sampleCount = renderTargetDesc.colorAttachmentDescs[0].sampleCount;
    else if (renderTargetDesc.depthStencilAttachmentDesc.has_value())
        sampleCount = renderTargetDesc.depthStencilAttachmentDesc.value().sampleCount;
    compatibleHashStruct.sampleCount = sampleCount;
    fullHashStruct.sampleCount = sampleCount;

    for (uint32 i = 0; i < renderTargetDesc.colorAttachmentDescs.size(); i++)
    {
        ColorAttachmentInfo info
        {
            .format = renderTargetDesc.colorAttachmentDescs[i].format,
            .loadOp = RHILoadOp::Clear,
            .storeOp = RHIStoreOp::Store,
        };
        colorAttachmentInfos.push_back(info);

        compatibleHashStruct.formats[i] = renderTargetDesc.colorAttachmentDescs[i].format;
        fullHashStruct.formats[i] = renderTargetDesc.colorAttachmentDescs[i].format;
        fullHashStruct.loadOps[i] = RHILoadOp::Clear;
        fullHashStruct.storeOps[i] = RHIStoreOp::Store;
    }
    if (renderTargetDesc.depthStencilAttachmentDesc.has_value())
    {
        uint32 index = renderTargetDesc.colorAttachmentDescs.size();

        DepthStencilAttachmentInfo info
        {
            .format = renderTargetDesc.depthStencilAttachmentDesc.value().format,
            .loadOp = RHILoadOp::Clear,
            .storeOp = RHIStoreOp::Store,
        };
        depthStencilAttachmentInfo = info;

        compatibleHashStruct.formats[index] = renderTargetDesc.depthStencilAttachmentDesc.value().format;
        fullHashStruct.formats[index] = renderTargetDesc.depthStencilAttachmentDesc.value().format;
        fullHashStruct.loadOps[index] = RHILoadOp::Clear;
        fullHashStruct.storeOps[index] = RHIStoreOp::Store;
    }
    
    for (const auto &attachment : renderTargetDesc.colorAttachmentDescs)
        if (attachment.sampleCount != sampleCount)
            Log::Fatal("Graphics pipeline attachments must have identical sample counts");
    if (renderTargetDesc.depthStencilAttachmentDesc &&
        renderTargetDesc.depthStencilAttachmentDesc->sampleCount != sampleCount)
        Log::Fatal("Graphics pipeline attachments must have identical sample counts");

    compatibleKey = compatibleHashStruct;
    fullKey = fullHashStruct;
}

VulkanRenderPass::VulkanRenderPass(const VulkanRenderTargetInfo &renderTargetInfo, VulkanDevice &device)
    : handle(nullptr)
{
    vk::RenderPassCreateInfo createInfo;

    // 附件描述
    std::vector<vk::AttachmentDescription> attachmentDescs;
    for (size_t i = 0; i < renderTargetInfo.colorAttachmentInfos.size(); i++)
    {
        auto attachmentInfo = renderTargetInfo.colorAttachmentInfos[i];

        vk::AttachmentDescription attachmentDesc;
        attachmentDesc.setFormat(ImageFormatToVulkanType(attachmentInfo.format))
                      .setInitialLayout(ImageLayoutToVulkanType(ImageLayout::ColorAttachment))
                      .setFinalLayout(ImageLayoutToVulkanType(ImageLayout::ColorAttachment))
                      .setLoadOp(RHILoadOpToVulkanType(attachmentInfo.loadOp))
                      .setStoreOp(RHIStoreOpToVulkanType(attachmentInfo.storeOp))
                      .setStencilLoadOp(vk::AttachmentLoadOp::eDontCare)
                      .setStencilStoreOp(vk::AttachmentStoreOp::eDontCare)
                      .setSamples(SampleCountToVulkanType(renderTargetInfo.sampleCount));
        attachmentDescs.push_back(attachmentDesc);
    }
    if (renderTargetInfo.depthStencilAttachmentInfo.has_value())
    {
        auto &attachmentInfo = renderTargetInfo.depthStencilAttachmentInfo.value();
        auto stencilLoadOp = vk::AttachmentLoadOp::eDontCare;
        auto stencilStoreOp = vk::AttachmentStoreOp::eDontCare;
        if (attachmentInfo.format == ImageFormat::DEPTH24STENCIL8)
        {
            stencilLoadOp = RHILoadOpToVulkanType(attachmentInfo.loadOp);
            stencilStoreOp = RHIStoreOpToVulkanType(attachmentInfo.storeOp);
        }
        vk::AttachmentDescription attachmentDesc;
        attachmentDesc.setFormat(ImageFormatToVulkanType(attachmentInfo.format))
                      .setInitialLayout(ImageLayoutToVulkanType(ImageLayout::DepthStencilAttachment))
                      .setFinalLayout(ImageLayoutToVulkanType(ImageLayout::DepthStencilAttachment))
                      .setLoadOp(RHILoadOpToVulkanType(attachmentInfo.loadOp))
                      .setStoreOp(RHIStoreOpToVulkanType(attachmentInfo.storeOp))
                      .setStencilLoadOp(stencilLoadOp)
                      .setStencilStoreOp(stencilStoreOp)
                      .setSamples(SampleCountToVulkanType(renderTargetInfo.sampleCount));
        attachmentDescs.push_back(attachmentDesc);
    }
    createInfo.setAttachments(attachmentDescs);
               
    // 子通道
    vk::SubpassDescription subpass;
    vk::AttachmentReference depthStencilAttachRef;                                     
    std::vector<vk::AttachmentReference> colorAttachRefs;

    for (uint32 i = 0; i < renderTargetInfo.colorAttachmentInfos.size(); i++)
    {
        vk::AttachmentReference attachmentRef;
        attachmentRef.setAttachment(i)
                     .setLayout(vk::ImageLayout::eColorAttachmentOptimal);
        colorAttachRefs.push_back(attachmentRef);
    }
    
    if (renderTargetInfo.depthStencilAttachmentInfo.has_value())
    {
        uint32 depthStencilAttachIndex = renderTargetInfo.colorAttachmentInfos.size();
        depthStencilAttachRef.setAttachment(depthStencilAttachIndex)
                             .setLayout(vk::ImageLayout::eDepthStencilAttachmentOptimal);
    }

    subpass.setPipelineBindPoint(vk::PipelineBindPoint::eGraphics) // TODO: 指定 Pipeline 类型
           .setColorAttachments(colorAttachRefs);

    if (renderTargetInfo.depthStencilAttachmentInfo.has_value())
    {
        subpass.setPDepthStencilAttachment(&depthStencilAttachRef);
    }

    createInfo.setSubpasses(subpass);

    handle = device.GetHandle().createRenderPass(createInfo);

}

VulkanRenderPass* VulkanRenderPassManager::GetOrCreateRenderPass(const VulkanRenderTargetInfo& renderTargetInfo)
{
    if (renderPasses.contains(renderTargetInfo.fullKey))
    {
        return renderPasses[renderTargetInfo.fullKey].get();
    }
    
    renderPasses[renderTargetInfo.fullKey] = CreateScope<VulkanRenderPass>(renderTargetInfo, device);

    return renderPasses[renderTargetInfo.fullKey].get();
}

void VulkanRenderPassManager::OnDestroyTexture(VulkanTextureBase *texture)
{
    for (auto &[hash, frameBufferList] : frameBuffers)
    {
        frameBufferList.erase(
            std::remove_if(frameBufferList.begin(), frameBufferList.end(), [texture](auto &fb) { return fb->ContainTexture(texture); }),
             frameBufferList.end());
    }
}
    
VulkanFrameBuffer::VulkanFrameBuffer(const RHIRenderPassInfo &renderPassInfo, const VulkanRenderTargetInfo &renderTargetInfo, VulkanRenderPass &renderPass, VulkanDevice &device)
    : handle(nullptr)
{
    std::vector<vk::ImageView> attachmentImageViews;
    for (auto &colorAttachment : renderPassInfo.colorAttachments)
    {
        auto vkTexture = static_cast<VulkanTextureBase *>(colorAttachment.texture);
        auto &imageView = vkTexture->GetImageView();
        colorAttachments.push_back(*imageView);
        attachmentImageViews.push_back(*imageView);
    }
    if (renderPassInfo.depthStencilAttachment.has_value())
    {
        auto vkTexture = static_cast<VulkanTextureBase *>(renderPassInfo.depthStencilAttachment.value().texture);
        auto &imageView = vkTexture->GetImageView();
        depthStencilAttachment = *imageView;
        attachmentImageViews.push_back(*imageView);
    }

    if (!renderPassInfo.colorAttachments.empty())
    {
        width = renderPassInfo.colorAttachments[0].texture->GetWidth();
        height = renderPassInfo.colorAttachments[0].texture->GetHeight();
    }
    else if (renderPassInfo.depthStencilAttachment.has_value())
    {
        width = renderPassInfo.depthStencilAttachment.value().texture->GetWidth();
        height = renderPassInfo.depthStencilAttachment.value().texture->GetHeight();
    }
    else 
    {
        Log::Fatal("Framebuffer has no attachments");
    }

    vk::FramebufferCreateInfo createInfo;
    createInfo.setAttachments(attachmentImageViews)
              .setWidth(width)
              .setHeight(height)
              .setRenderPass(*renderPass.GetHandle())
              .setLayers(1);

    handle = device.GetHandle().createFramebuffer(createInfo);
}

bool VulkanFrameBuffer::Matches(const RHIRenderPassInfo &renderPassInfo)
{
    if (colorAttachments.size() != renderPassInfo.colorAttachments.size())
    {
        return false;
    }
    if (renderPassInfo.depthStencilAttachment.has_value())
    {
        auto *vkTexture = static_cast<VulkanTextureBase *>(renderPassInfo.depthStencilAttachment.value().texture);
        if (*vkTexture->GetImageView() != depthStencilAttachment.value())
        {
            return false;
        }
    }
    else if (depthStencilAttachment.has_value())
    {
        return false;
    }
    for (auto [index, colorAttachmentInfo] : std::views::enumerate(renderPassInfo.colorAttachments))
    {
        auto *vkTexture = static_cast<VulkanTextureBase *>(colorAttachmentInfo.texture);
        if (*vkTexture->GetImageView() != colorAttachments[index])
        {
            return false;
        }
    }
    return true;
}

bool VulkanFrameBuffer::ContainTexture(VulkanTextureBase *texture) const
{
    for (auto &colorAttachment : colorAttachments)
    {
        if (*texture->GetImageView() == colorAttachment) return true;
    }
    if (depthStencilAttachment.has_value())
    {
        if (*texture->GetImageView() == depthStencilAttachment.value()) return true;
    }
    return false;
}

void VulkanRenderPassManager::ClearFrameBuffers()
{
    frameBuffers.clear();
}

VulkanFrameBuffer *VulkanRenderPassManager::GetOrCreateFrameBuffer(const VulkanRenderTargetInfo &renderTargetInfo, const RHIRenderPassInfo &renderPassInfo, VulkanRenderPass &renderPass)
{
    const auto &frameBufferHash = renderTargetInfo.compatibleKey;

    auto FindFrameBufferInList = [&](FrameBufferList &list)
    {
        VulkanFrameBuffer *result = nullptr;

        for (auto &frameBuffer : list)
        {
            if (frameBuffer->Matches(renderPassInfo))
            {
                result = frameBuffer.get();
                break;
            }
        }
        return result;
    };
    
    FrameBufferList *frameBufferList;
    if (frameBuffers.contains(frameBufferHash))
    {
        frameBufferList = &frameBuffers[frameBufferHash];
        auto result = FindFrameBufferInList(*frameBufferList);
        if (result)
        {
            return result;
        }
    }
    else 
    {
        frameBuffers[frameBufferHash] = std::vector<Scope<VulkanFrameBuffer>>();
        frameBufferList = &frameBuffers[frameBufferHash];
    }
    
    auto newFrameBuffer = CreateScope<VulkanFrameBuffer>(renderPassInfo, renderTargetInfo, renderPass, device);
    frameBufferList->push_back(MoveTemp(newFrameBuffer));

    return frameBufferList->back().get();
}

}
