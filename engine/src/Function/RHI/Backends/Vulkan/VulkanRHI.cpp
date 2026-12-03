#include "Function/RHI/Backends/Vulkan/VulkanRHI.h"
#include "Function/RHI/Backends/Vulkan/VulkanBuffer.h"
#include "Function/RHI/Backends/Vulkan/VulkanTexture.h"
#include "Function/RHI/Backends/Vulkan/VulkanPipeline.h"
#include "Function/RHI/Backends/Vulkan/VulkanShader.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Function/RHI/Backends/Vulkan/VulkanViewport.h"
#include "Function/RHI/ShaderCompiler/GlslCompiler.h"
#include "Function/RHI/ShaderCompiler/SpirvReflection.h"

#include "Platform/PlatformWindow/PlatformWindow.h"

#include <SDL3/SDL_vulkan.h>

namespace Zafkiel 
{
namespace
{
PFN_vkGetInstanceProcAddr GetSDLVulkanLoader()
{
    auto proc = reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
    if (!proc) Log::Fatal("SDL Vulkan loader is unavailable: {}", SDL_GetError());
    return proc;
}

bool HasName(const auto &properties, const char *requiredName)
{
    return std::ranges::any_of(properties, [requiredName](const auto &property)
    {
        return std::strcmp(property.extensionName, requiredName) == 0;
    });
}

bool HasLayer(const std::vector<vk::LayerProperties> &properties, const char *requiredName)
{
    return std::ranges::any_of(properties, [requiredName](const vk::LayerProperties &property)
    {
        return std::strcmp(property.layerName, requiredName) == 0;
    });
}

bool IsSuitableDevice(const vk::raii::PhysicalDevice &physicalDevice)
{
    const auto extensions = physicalDevice.enumerateDeviceExtensionProperties();
    if (!HasName(extensions, vk::KHRSwapchainExtensionName) ||
        !HasName(extensions, vk::EXTSwapchainMaintenance1ExtensionName))
        return false;

    const auto features = physicalDevice.getFeatures2<vk::PhysicalDeviceFeatures2,
        vk::PhysicalDeviceVulkan12Features, vk::PhysicalDeviceSwapchainMaintenance1FeaturesEXT>();
    if (!features.get<vk::PhysicalDeviceVulkan12Features>().timelineSemaphore ||
        !features.get<vk::PhysicalDeviceSwapchainMaintenance1FeaturesEXT>().swapchainMaintenance1)
        return false;

    return std::ranges::any_of(physicalDevice.getQueueFamilyProperties(), [](const vk::QueueFamilyProperties &queue)
    {
        return static_cast<bool>(queue.queueFlags & vk::QueueFlagBits::eGraphics);
    });
}
}

VulkanRHI::VulkanRHI()
    // SDL 的 surface 与 RHI 共用同一加载器，不能再独立 dlopen 另一个版本的 libvulkan。
    : context(GetSDLVulkanLoader()), instance(nullptr)
{
    // 创建 vk::Instance
    vk::InstanceCreateInfo createInfo;
    vk::ApplicationInfo appInfo;
    appInfo.setApiVersion(VK_API_VERSION_1_4);

    createInfo.setPApplicationInfo(&appInfo);

    uint32 extensionCount = 0;
    const char *const *extensions = SDL_Vulkan_GetInstanceExtensions(&extensionCount);
    if (!extensions || extensionCount == 0)
        Log::Fatal("{}", std::format("SDL did not provide Vulkan instance extensions: {}", SDL_GetError()));

    std::vector<const char *> fullExtensions;
    
    for (size_t i = 0; i < extensionCount; i++)
        fullExtensions.push_back(extensions[i]);
    
    fullExtensions.push_back(vk::EXTSurfaceMaintenance1ExtensionName);     // 
    fullExtensions.push_back(vk::KHRGetSurfaceCapabilities2ExtensionName); // swapchain 同步扩展 

    const auto availableExtensions = context.enumerateInstanceExtensionProperties();
    for (const char *extension : fullExtensions)
        if (!HasName(availableExtensions, extension))
            Log::Fatal("{}", std::format("Required Vulkan instance extension is unavailable: {}", extension));

    std::vector<const char *> layers;
    constexpr const char *validationLayer = "VK_LAYER_KHRONOS_validation";
    if (HasLayer(context.enumerateInstanceLayerProperties(), validationLayer))
        layers.push_back(validationLayer);
    else
        Log::Warn("Vulkan validation layer is unavailable; continuing without it");
    createInfo.setPpEnabledLayerNames(layers.data())
              .setEnabledLayerCount(layers.size())
              .setEnabledExtensionCount(fullExtensions.size())
              .setPpEnabledExtensionNames(fullExtensions.data());

    instance = context.createInstance(createInfo);

    // 选择物理设备
    auto physicalDevices = instance.enumeratePhysicalDevices();
    if (physicalDevices.empty()) Log::Fatal("No Vulkan physical device is available");

    auto selected = std::ranges::find_if(physicalDevices, [](const vk::raii::PhysicalDevice &candidate)
    {
        return IsSuitableDevice(candidate) &&
               candidate.getProperties().deviceType == vk::PhysicalDeviceType::eDiscreteGpu;
    });
    if (selected == physicalDevices.end())
        selected = std::ranges::find_if(physicalDevices, IsSuitableDevice);
    if (selected == physicalDevices.end())
        Log::Fatal("No Vulkan device satisfies Zafkiel's queue, swapchain and timeline requirements");

    device = CreateScope<VulkanDevice>(MoveTemp(*selected));
}

void VulkanRHI::WaitIdle()
{
    device->GetHandle().waitIdle();
}

RHISubmissionId VulkanRHI::GetLastSubmittedSubmission() const
{
    return device->GetGraphicsQueue().GetLastSubmittedSubmission();
}

RHISubmissionId VulkanRHI::GetCompletedSubmission() const
{
    return device->GetGraphicsQueue().GetCompletedSubmission();
}

void VulkanRHI::WaitForSubmission(RHISubmissionId submission)
{
    device->GetGraphicsQueue().WaitForSubmission(submission);
}

Ref<RHIBuffer> VulkanRHI::CreateBuffer(RHICommandList &RHICmdList, const RHIBufferDesc &desc, const void *data) 
{
    return CreateRef<VulkanBuffer>(desc, RHICmdList, *device.get(), data);
}

Ref<RHITexture> VulkanRHI::CreateTexture(RHICommandList &RHICmdList, const RHITextureDesc &desc, Buffer data)
{
    return CreateRef<VulkanTexture>(desc, RHICmdList, *device.get(), data);
}

Ref<RHITexture> VulkanRHI::CreateTextureView(RHITexture *texture, const RHITextureViewDesc &desc)
{
    return CreateRef<VulkanTextureView>(static_cast<VulkanTexture *>(texture), desc, *device);
}

Ref<RHIGraphicsPipeline> VulkanRHI::CreateGraphicsPipeline(const RHIGraphicsPipelineDesc &desc) 
{
    return CreateRef<VulkanGraphicsPipeline>(desc, *device.get());
}

Ref<RHIComputePipeline> VulkanRHI::CreateComputePipeline(const RHIComputePipelineDesc &desc)
{
    return CreateRef<VulkanComputePipeline>(desc, *device);
}

Ref<RHIVertexShader> VulkanRHI::CreateVertexShader(const Path &path)
{
    std::string source = FileSystem::ReadText(FileSystem::ResolveEngineAssetPath(path));

    GlslCompiler compiler(FileSystem::ResolveEngineAssetPath(path).parent_path());

    ScopedBuffer code = compiler.Compile(source, GraphicsAPI::Vulkan, ShaderType::Vertex, path.filename().stem().string());

    return device->GetShaderRegistry().CreateShader<VulkanVertexShader>(code, *device.get(), compiler.GetReflection());
}

Ref<RHIFragmentShader> VulkanRHI::CreateFragmentShader(const Path &path)
{
    std::string source = FileSystem::ReadText(FileSystem::ResolveEngineAssetPath(path));

    GlslCompiler compiler(FileSystem::ResolveEngineAssetPath(path).parent_path());

    ScopedBuffer code = compiler.Compile(source, GraphicsAPI::Vulkan, ShaderType::Fragment, path.filename().stem().string());

    return device->GetShaderRegistry().CreateShader<VulkanFragmentShader>(code, *device.get(), compiler.GetReflection());
}

Ref<RHIComputeShader> VulkanRHI::CreateComputeShader(const Path &path)
{
    const std::string source = FileSystem::ReadText(FileSystem::ResolveEngineAssetPath(path));
    GlslCompiler compiler(FileSystem::ResolveEngineAssetPath(path).parent_path());
    ScopedBuffer code = compiler.Compile(
        source, GraphicsAPI::Vulkan, ShaderType::Compute, path.filename().stem().string());
    return device->GetShaderRegistry().CreateShader<VulkanComputeShader>(
        code, *device, compiler.GetReflection());
}

Ref<RHIViewport> VulkanRHI::CreateViewport(PlatformWindow *window) 
{
    return CreateRef<VulkanViewport>(window, instance, *device.get());
}

Ref<DynamicUniformBufferContent> VulkanRHI::CreateDynamicUniformBufferContent(uint32 maxSize, const ShaderReflection::UniformBlock *uniformBlock) 
{
    uint32 alignment = device->GetMinUniformBufferOffsetAlignment();

    return CreateRef<DynamicUniformBufferContent>(maxSize, uniformBlock, alignment);
}

}
