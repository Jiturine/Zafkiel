#include "Function/RHI/Backends/Vulkan/VulkanSwapchain.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Function/RHI/Backends/Vulkan/VulkanQueue.h"
#include "Function/RHI/Backends/Vulkan/VulkanTexture.h"
#include "Platform/PlatformWindow/PlatformWindow.h"
#include <SDL3/SDL_vulkan.h>

namespace Zafkiel 
{
  
VulkanSwapchainTexture::VulkanSwapchainTexture(uint32 width, uint32 height, vk::Image image, vk::SurfaceFormatKHR surfaceFormat, VulkanDevice &device)
    : VulkanTextureBase(RHITextureDesc {
        .width = width,
        .height = height,
        .format = VulkanFormatToImageFormat(surfaceFormat.format),
        .usages = ImageUsageFlags::ColorAttachment,
        // 交换链图像初始处于未定义布局，只有 vkAcquireNextImageKHR 返回该图像后，
        // 才允许对它进行布局转换。
        .initialState = RHITextureState::Undefined(),
        .sampleCount = 1,
    }), imageView(nullptr), image(image)
{
    vk::ImageViewCreateInfo createInfo;
    vk::ComponentMapping mapping;
    vk::ImageSubresourceRange range;
    range.setBaseMipLevel(0)
            .setLevelCount(1)
            .setBaseArrayLayer(0)
            .setLayerCount(1)
            .setAspectMask(vk::ImageAspectFlagBits::eColor);

    createInfo.setImage(image)
                .setViewType(vk::ImageViewType::e2D)
                .setComponents(mapping)
                .setFormat(surfaceFormat.format)
                .setSubresourceRange(range);
    
    imageView = device.GetHandle().createImageView(createInfo);

}

VulkanSwapchain::VulkanSwapchain(PlatformWindow *window, vk::raii::Instance &instance, VulkanDevice &device, uint32 width, uint32 height)
    : width(width), height(height), handle(nullptr), device(device), surface(nullptr)
{
    VkSurfaceKHR cStyleSurface;
    bool success = SDL_Vulkan_CreateSurface(window->GetHandle(), *instance, nullptr, &cStyleSurface);
    if (!success)
    {
        Log::Fatal("{}", std::format("Error when creating Vulkan surface: {}", SDL_GetError()));
    }
    surface = vk::raii::SurfaceKHR(instance, cStyleSurface);

    if (!device.GetPhysicalHandle().getSurfaceSupportKHR(
            device.GetGraphicsQueue().GetQueueFamilyIndex(), surface))
        Log::Fatal("The selected Vulkan graphics queue cannot present to this window surface");
    
    auto formats = device.GetPhysicalHandle().getSurfaceFormatsKHR(surface);
    if (formats.empty()) Log::Fatal("Vulkan surface exposes no usable formats");
    surfaceFormat = formats[0];
    for (const auto &format : formats)
    {
        if (format.format == vk::Format::eR8G8B8A8Unorm && format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear)
        {
            surfaceFormat = format;
            break;
        }
    }
    auto presentModes = device.GetPhysicalHandle().getSurfacePresentModesKHR(surface);
    if (presentModes.empty()) Log::Fatal("Vulkan surface exposes no present modes");
    presentMode = vk::PresentModeKHR::eFifo;
    for (const auto &present : presentModes)
    {
        if (present == vk::PresentModeKHR::eMailbox)
        {
            presentMode = present;
            break;
        }
    }
    Invalidate();
}

void VulkanSwapchain::Invalidate()
{
    device.GetHandle().waitIdle();

    auto capabilities = device.GetPhysicalHandle().getSurfaceCapabilitiesKHR(surface);
    if (!(capabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eColorAttachment))
        Log::Fatal("Vulkan surface does not support color-attachment swapchain images");
    if (capabilities.currentExtent.width != std::numeric_limits<uint32>::max())
    {
        width = capabilities.currentExtent.width;
        height = capabilities.currentExtent.height;
    }
    else
    {
        width = std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        height = std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }

    uint32 requestedImageCount = std::max(3u, capabilities.minImageCount);
    if (capabilities.maxImageCount != 0)
        requestedImageCount = std::min(requestedImageCount, capabilities.maxImageCount);

    vk::CompositeAlphaFlagBitsKHR compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque;
    if (!(capabilities.supportedCompositeAlpha & compositeAlpha))
    {
        constexpr vk::CompositeAlphaFlagBitsKHR candidates[] = {
            vk::CompositeAlphaFlagBitsKHR::ePreMultiplied,
            vk::CompositeAlphaFlagBitsKHR::ePostMultiplied,
            vk::CompositeAlphaFlagBitsKHR::eInherit,
        };
        for (vk::CompositeAlphaFlagBitsKHR candidate : candidates)
        {
            if (capabilities.supportedCompositeAlpha & candidate)
            {
                compositeAlpha = candidate;
                break;
            }
        }
    }
    if (!(capabilities.supportedCompositeAlpha & compositeAlpha))
        Log::Fatal("Vulkan surface exposes no supported composite alpha mode");

    // 先销毁引用交换链图像视图的帧缓冲，再销毁图像视图，最后销毁旧交换链图像。
    device.GetRenderPassManager().ClearFrameBuffers();
    swapchainTextures.clear();
    imageAvailableSemaphores.clear();
    renderFinishedSemaphores.clear();
    fences.clear();

    vk::raii::SwapchainKHR oldSwapchain = MoveTemp(handle);

    vk::SwapchainCreateInfoKHR createInfo;
    createInfo.setClipped(true)
              .setImageArrayLayers(1)
              .setImageUsage(vk::ImageUsageFlagBits::eColorAttachment)
              .setCompositeAlpha(compositeAlpha)
              .setSurface(surface)
              .setImageColorSpace(surfaceFormat.colorSpace)
              .setImageFormat(surfaceFormat.format)
              .setImageExtent({width, height})
              .setMinImageCount(requestedImageCount)
              .setPresentMode(presentMode)
              .setPreTransform(capabilities.currentTransform);

    auto queueFamilyIndex = device.graphicsQueue->GetQueueFamilyIndex();
    createInfo.setQueueFamilyIndices(queueFamilyIndex)
              .setImageSharingMode(vk::SharingMode::eExclusive);

    if (*oldSwapchain)
    {
        createInfo.setOldSwapchain(*oldSwapchain);
    }

    handle = device.GetHandle().createSwapchainKHR(createInfo);

    auto images = handle.getImages();

    for (auto &image : images)
    {
        auto swapchainTexture = CreateRef<VulkanSwapchainTexture>(width, height, image, surfaceFormat, device);

        swapchainTextures.push_back(swapchainTexture);
    }

    frameCount = static_cast<uint32>(images.size());
    semaphoreIndex = frameCount - 1;
    recreateAfterPresent = false;
    for (uint32 i = 0; i < frameCount; i++)
    {
        imageAvailableSemaphores.push_back(device.GetHandle().createSemaphore({}));
        renderFinishedSemaphores.push_back(device.GetHandle().createSemaphore({}));
        
        vk::FenceCreateInfo fenceCreateInfo;
        fenceCreateInfo.setFlags(vk::FenceCreateFlagBits::eSignaled);
        fences.push_back(device.GetHandle().createFence(fenceCreateInfo));
    }
}

void VulkanSwapchain::Resize(uint32 width, uint32 height)
{
    this->width = width;
    this->height = height;
    Invalidate();
}

uint32 VulkanSwapchain::AcquireNextImageIndex()
{
    for (;;)
    {
        const uint32 nextSemaphoreIndex = (semaphoreIndex + 1) % imageAvailableSemaphores.size();

        auto waitResult = device.GetHandle().waitForFences(*fences[nextSemaphoreIndex], true, std::numeric_limits<uint64_t>::max());
        if (waitResult != vk::Result::eSuccess)
            Log::Fatal("Failed waiting for Vulkan presentation fence");

        device.GetHandle().resetFences(*fences[nextSemaphoreIndex]);

        uint32 imageIndex = 0;
        const VkResult result = device.GetHandle().getDispatcher()->vkAcquireNextImageKHR(
            static_cast<VkDevice>(*device.GetHandle()), static_cast<VkSwapchainKHR>(*handle),
            std::numeric_limits<uint64_t>::max(),
            static_cast<VkSemaphore>(*imageAvailableSemaphores[nextSemaphoreIndex]), VK_NULL_HANDLE, &imageIndex);
        if (result == VK_ERROR_OUT_OF_DATE_KHR)
        {
            Invalidate();
            continue;
        }
        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
            Log::Fatal("Failed acquiring Vulkan swapchain image: {}", static_cast<int>(result));
        semaphoreIndex = nextSemaphoreIndex;
        curImageIndex = imageIndex;
        recreateAfterPresent = result == VK_SUBOPTIMAL_KHR;
        return curImageIndex;
    }
}

VulkanSwapchainTexture *VulkanSwapchain::GetCurrentAvailableTexture()
{
    uint32 index = AcquireNextImageIndex();
    return swapchainTextures[index].get();
}

void VulkanSwapchain::Present()
{
    auto payload = device.GetGraphicsContext()->GetPayload(VulkanPayloadPhase::Execute);
    payload->waitSemaphores.push_back({
        .semaphore = imageAvailableSemaphores[semaphoreIndex],
        .waitStages = vk::PipelineStageFlagBits::eColorAttachmentOutput,
        .waitValue = 0, // 二值信号量忽略此数值。
    });
    payload->signalSemaphores.push_back({
        .semaphore = renderFinishedSemaphores[semaphoreIndex],
        .signalValue = 0, // 二值信号量忽略此数值。
    });

    device.GetGraphicsContext()->Submit();
    
    vk::StructureChain<vk::PresentInfoKHR, vk::SwapchainPresentFenceInfoEXT> presentChain;
    presentChain.get().setWaitSemaphores(*renderFinishedSemaphores[semaphoreIndex])
                      .setSwapchains(*handle)
                      .setImageIndices(curImageIndex);
    presentChain.get<vk::SwapchainPresentFenceInfoEXT>().setSwapchainCount(1)
                                                        .setFences(*fences[semaphoreIndex]);
    const VkResult result = device.GetHandle().getDispatcher()->vkQueuePresentKHR(
        static_cast<VkQueue>(*device.GetGraphicsQueue().GetHandle()),
        reinterpret_cast<const VkPresentInfoKHR *>(&presentChain.get()));
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR && result != VK_ERROR_OUT_OF_DATE_KHR)
        Log::Fatal("Failed presenting Vulkan swapchain image: {}", static_cast<int>(result));
    swapchainTextures[curImageIndex]->MarkPresented();
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || recreateAfterPresent)
        Invalidate();
}

}
