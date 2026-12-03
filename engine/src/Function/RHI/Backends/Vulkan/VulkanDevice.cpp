#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Function/RHI/Backends/Vulkan/VulkanQueue.h"

namespace Zafkiel 
{

VulkanDevice::VulkanDevice(vk::raii::PhysicalDevice tmpPhysicalDevice)
    : physicalDevice(MoveTemp(tmpPhysicalDevice)), device(nullptr), graphicsQueue(nullptr)
{
    // 选择队列族
    auto properties = physicalDevice.getQueueFamilyProperties();
    std::optional<uint32> optGraphicsQueueIndex;
    for (int i = 0; i < properties.size(); i++)
    {
        if (properties[i].queueFlags & vk::QueueFlagBits::eGraphics)
            optGraphicsQueueIndex = i;
        if (optGraphicsQueueIndex.has_value())
            break;
    }
    if (!optGraphicsQueueIndex.has_value())
        Log::Fatal("Vulkan device has no graphics-capable queue family");
    
    minUniformBufferOffsetAlignment = this->physicalDevice.getProperties().limits.minUniformBufferOffsetAlignment;
    
    const auto availableExtensions = physicalDevice.enumerateDeviceExtensionProperties();
    auto hasExtension = [&](const char *name)
    {
        return std::ranges::any_of(availableExtensions, [name](const vk::ExtensionProperties &property)
        {
            return std::strcmp(property.extensionName, name) == 0;
        });
    };
    constexpr const char *requiredExtensions[] = {
        vk::KHRSwapchainExtensionName,
        vk::EXTSwapchainMaintenance1ExtensionName,
    };
    for (const char *extension : requiredExtensions)
        if (!hasExtension(extension))
            Log::Fatal("{}", std::format("Required Vulkan device extension is unavailable: {}", extension));

    const auto featureChain = physicalDevice.getFeatures2<vk::PhysicalDeviceFeatures2,
        vk::PhysicalDeviceVulkan12Features, vk::PhysicalDeviceSwapchainMaintenance1FeaturesEXT>();
    if (!featureChain.get<vk::PhysicalDeviceVulkan12Features>().timelineSemaphore)
        Log::Fatal("Zafkiel requires Vulkan timeline semaphore support");
    if (!featureChain.get<vk::PhysicalDeviceSwapchainMaintenance1FeaturesEXT>().swapchainMaintenance1)
        Log::Fatal("Zafkiel requires Vulkan swapchain maintenance1 support");

    vk::StructureChain<vk::DeviceCreateInfo,
                       vk::PhysicalDeviceVulkan12Features,
                       vk::PhysicalDeviceSwapchainMaintenance1FeaturesEXT> deviceChain;
    
    std::vector<vk::DeviceQueueCreateInfo> queueCreateInfos;
    float priorities = 1.0f;

    vk::DeviceQueueCreateInfo queueCreateInfo;
    queueCreateInfo.setQueuePriorities(priorities)
                    .setQueueCount(1)
                    .setQueueFamilyIndex(optGraphicsQueueIndex.value());
    queueCreateInfos.push_back(queueCreateInfo);

    deviceChain.get().setQueueCreateInfos(queueCreateInfo);

    std::vector<const char *> deviceExtensions 
    { 
        vk::KHRSwapchainExtensionName,
        vk::EXTSwapchainMaintenance1ExtensionName,
    };
    deviceChain.get().setEnabledExtensionCount(deviceExtensions.size())
                     .setPpEnabledExtensionNames(deviceExtensions.data());
    deviceChain.get<vk::PhysicalDeviceSwapchainMaintenance1FeaturesEXT>().setSwapchainMaintenance1(true);
    deviceChain.get<vk::PhysicalDeviceVulkan12Features>().setTimelineSemaphore(true);
    vk::PhysicalDeviceFeatures coreFeatures;
    coreFeatures.setImageCubeArray(featureChain.get<vk::PhysicalDeviceFeatures2>().features.imageCubeArray);
    deviceChain.get().setPEnabledFeatures(&coreFeatures);

    device = physicalDevice.createDevice(deviceChain.get());
    
    graphicsQueue = CreateScope<VulkanQueue>(*this, optGraphicsQueueIndex.value());
    
    presentQueue = graphicsQueue.get();
    
    renderPassManager = CreateScope<VulkanRenderPassManager>(*this);

    descriptorManager = CreateScope<VulkanDescriptorManager>(*this);

    graphicsContext = CreateScope<VulkanGraphicsContext>(*graphicsQueue.get(), *this);

    shaderRegistry = CreateScope<VulkanShaderRegistry>();
}

VulkanDevice::~VulkanDevice()
{
    if (*device) device.waitIdle();

    // 这些成员之间存在相互引用，安全销毁顺序不同于 C++ 自动采用的声明逆序。
    graphicsContext.reset();
    descriptorManager.reset(); // 可能释放纹理，而纹理销毁时需要通知 RenderPass 管理器
    renderPassManager.reset();
    shaderRegistry.reset();
    graphicsQueue.reset();
}

void VulkanDevice::NotifySubmitted(RHISubmissionId submission)
{
    descriptorManager->OnSubmitted(submission);
    const RHISubmissionId completedSubmission = graphicsQueue->GetCompletedSubmission();
    descriptorManager->Collect(completedSubmission);
}

}
