#include "Function/RHI/Backends/Vulkan/VulkanTexture.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Function/RHI/Backends/Vulkan/VulkanBuffer.h"

namespace Zafkiel
{
namespace
{
vk::ImageViewType ImageViewType(TextureDimension dimension, uint32 layers)
{
    switch (dimension)
    {
    case TextureDimension::Texture2D: return vk::ImageViewType::e2D;
    case TextureDimension::Texture2DArray: return vk::ImageViewType::e2DArray;
    case TextureDimension::TextureCube:
        return layers == 6 ? vk::ImageViewType::eCube : vk::ImageViewType::eCubeArray;
    }
    Log::Fatal("Unsupported Vulkan texture dimension");
}

RHITextureDesc MakeViewDesc(VulkanTexture *owner, const RHITextureViewDesc &view)
{
    return ResolveTextureViewDesc(owner->GetDesc(), view);
}
}

vk::Format ImageFormatToVulkanType(ImageFormat format)
{
    switch (format)
    {
        using enum ImageFormat;
    case R8: return vk::Format::eR8Unorm;
    case RG8: return vk::Format::eR8G8Unorm;
    case RGB8: return vk::Format::eR8G8B8Unorm;
    case RGBA8: return vk::Format::eR8G8B8A8Unorm;
    case BGR8: return vk::Format::eB8G8R8Unorm;
    case BGRA8: return vk::Format::eB8G8R8A8Unorm;
    case R8_sRGB: return vk::Format::eR8Srgb;
    case RG8_sRGB: return vk::Format::eR8G8Srgb;
    case RGB8_sRGB: return vk::Format::eR8G8B8Srgb;
    case RGBA8_sRGB: return vk::Format::eR8G8B8A8Srgb;
    case BGR8_sRGB: return vk::Format::eB8G8R8Srgb;
    case BGRA8_sRGB: return vk::Format::eB8G8R8A8Srgb;
    case RGB16F: return vk::Format::eR16G16B16Sfloat;
    case RGB32F: return vk::Format::eR32G32B32Sfloat;
    case RGBA16F: return vk::Format::eR16G16B16A16Sfloat;
    case RGBA32F: return vk::Format::eR32G32B32A32Sfloat;
    case R32UI: return vk::Format::eR32Uint;
    case R32F: return vk::Format::eR32Sfloat;
    case DEPTH24STENCIL8: return vk::Format::eD24UnormS8Uint;
    case DEPTH32F: return vk::Format::eD32Sfloat;
    default: { Log::Error("Unsupported Vulkan image format"); return vk::Format::eUndefined; }
    }
}

ImageFormat VulkanFormatToImageFormat(vk::Format format)
{
    switch (format)
    {
        using enum vk::Format;
    case eR8Unorm: return ImageFormat::R8;
    case eR8G8Unorm: return ImageFormat::RG8;
    case eR8G8B8Unorm: return ImageFormat::RGB8;
    case eR8G8B8A8Unorm: return ImageFormat::RGBA8;
    case eB8G8R8Unorm: return ImageFormat::BGR8;
    case eB8G8R8A8Unorm: return ImageFormat::BGRA8;
    case eR8Srgb: return ImageFormat::R8_sRGB;
    case eR8G8Srgb: return ImageFormat::RG8_sRGB;
    case eR8G8B8Srgb: return ImageFormat::RGB8_sRGB;
    case eR8G8B8A8Srgb: return ImageFormat::RGBA8_sRGB;
    case eB8G8R8Srgb: return ImageFormat::BGR8_sRGB;
    case eB8G8R8A8Srgb: return ImageFormat::BGRA8_sRGB;
    case eR16G16B16Sfloat: return ImageFormat::RGB16F;
    case eR32G32B32Sfloat: return ImageFormat::RGB32F;
    case eR16G16B16A16Sfloat: return ImageFormat::RGBA16F;
    case eR32G32B32A32Sfloat: return ImageFormat::RGBA32F;
    case eR32Uint: return ImageFormat::R32UI;
    case eR32Sfloat: return ImageFormat::R32F;
    case eD24UnormS8Uint: return ImageFormat::DEPTH24STENCIL8;
    case eD32Sfloat: return ImageFormat::DEPTH32F;
    default: { Log::Error("Unsupported Vulkan surface format"); return ImageFormat::None; }
    }
}

vk::ImageUsageFlags ImageUsageFlagsToVulkanType(ImageUsageFlags usage)
{
    vk::ImageUsageFlags result;
    if (EnumHasAnyFlags(usage, ImageUsageFlags::Upload))
        result |= vk::ImageUsageFlagBits::eTransferDst;
    if (EnumHasAnyFlags(usage, ImageUsageFlags::Sampled))
        result |= vk::ImageUsageFlagBits::eSampled;
    if (EnumHasAnyFlags(usage, ImageUsageFlags::ColorAttachment))
        result |= vk::ImageUsageFlagBits::eColorAttachment;
    if (EnumHasAnyFlags(usage, ImageUsageFlags::DepthAttachment))
        result |= vk::ImageUsageFlagBits::eDepthStencilAttachment;
    if (EnumHasAnyFlags(usage, ImageUsageFlags::Storage))
        result |= vk::ImageUsageFlagBits::eStorage;
    if (EnumHasAnyFlags(usage, ImageUsageFlags::CopySource))
        result |= vk::ImageUsageFlagBits::eTransferSrc;
    if (EnumHasAnyFlags(usage, ImageUsageFlags::CopyDestination))
        result |= vk::ImageUsageFlagBits::eTransferDst;
    return result;
}

vk::ImageLayout ImageLayoutToVulkanType(ImageLayout layout)
{
    switch (layout)
    {
        using enum ImageLayout;
    case Undefined: return vk::ImageLayout::eUndefined;
    case General: return vk::ImageLayout::eGeneral;
    case ShaderReadOnly: return vk::ImageLayout::eShaderReadOnlyOptimal;
    case ColorAttachment: return vk::ImageLayout::eColorAttachmentOptimal;
    case DepthStencilReadOnly: return vk::ImageLayout::eDepthStencilReadOnlyOptimal;
    case DepthAttachment: return vk::ImageLayout::eDepthStencilAttachmentOptimal;
    case DepthStencilAttachment: return vk::ImageLayout::eDepthStencilAttachmentOptimal;
    case TransferSource: return vk::ImageLayout::eTransferSrcOptimal;
    case TransferDestination: return vk::ImageLayout::eTransferDstOptimal;
    case PresentSrc: return vk::ImageLayout::ePresentSrcKHR;
    default: { Log::Error("Unsupported Vulkan image layout"); return vk::ImageLayout::eUndefined; }
    }
}

vk::SampleCountFlagBits SampleCountToVulkanType(uint32 sampleCount)
{
    switch (sampleCount) 
    {
    case 1: return vk::SampleCountFlagBits::e1;
    case 2: return vk::SampleCountFlagBits::e2;
    case 4: return vk::SampleCountFlagBits::e4;
    case 8: return vk::SampleCountFlagBits::e8;
    case 16: return vk::SampleCountFlagBits::e16;
    case 32: return vk::SampleCountFlagBits::e32;
    case 64: return vk::SampleCountFlagBits::e64;
    default:
        Log::Error("Unsupported Vulkan sample count: {}", sampleCount);
        return vk::SampleCountFlagBits::e1;
    }
}

vk::ImageAspectFlags ImageFormatToVulkanImageAspect(ImageFormat format)
{
    switch (format) 
    {
        using enum ImageFormat;
    case DEPTH24STENCIL8: return vk::ImageAspectFlagBits::eDepth | vk::ImageAspectFlagBits::eStencil;
    case DEPTH32F: return vk::ImageAspectFlagBits::eDepth;
    default: return vk::ImageAspectFlagBits::eColor; 
    }
}

vk::SamplerAddressMode TextureWrapToVulkanAddressMode(TextureWrap wrap)
{
    switch (wrap)
    {
        using enum TextureWrap;
    case Repeat: return vk::SamplerAddressMode::eRepeat;
    case Clamp: return vk::SamplerAddressMode::eClampToEdge;
    default: { Log::Error("Unsupported Vulkan texture wrap mode"); return vk::SamplerAddressMode::eRepeat; }
    }
}

vk::Filter FilterTypeToVulkanType(TextureFilter filter)
{
    switch (filter) 
    {
        using enum TextureFilter;
    case Nearest: return vk::Filter::eNearest;
    case Linear: return vk::Filter::eLinear;
    default: { Log::Error("Unsupported Vulkan texture filter"); return vk::Filter::eNearest; }
    }
}

VulkanTexture::VulkanTexture(const RHITextureDesc &desc, RHICommandList &cmdList, VulkanDevice &device, Buffer data)
    : VulkanTextureBase(desc), image(nullptr), imageView(nullptr), sampler(nullptr), memory(nullptr), device(device)
{
    if (desc.dimension == TextureDimension::TextureCube && desc.arrayLayers > 6 &&
        !device.GetPhysicalHandle().getFeatures().imageCubeArray)
        Log::Fatal("Vulkan device does not support cube-array textures");
    vk::ImageUsageFlags usages = ImageUsageFlagsToVulkanType(desc.usages);
    const vk::Format vkFormat = ImageFormatToVulkanType(desc.format);
    if (!usages) Log::Fatal("Vulkan texture has no Vulkan-compatible usages");

    vk::FormatFeatureFlags requiredFeatures;
    if (EnumHasAnyFlags(desc.usages, ImageUsageFlags::Sampled))
        requiredFeatures |= vk::FormatFeatureFlagBits::eSampledImage;
    if (EnumHasAnyFlags(desc.usages, ImageUsageFlags::Storage))
        requiredFeatures |= vk::FormatFeatureFlagBits::eStorageImage;
    if (EnumHasAnyFlags(desc.usages, ImageUsageFlags::ColorAttachment))
        requiredFeatures |= vk::FormatFeatureFlagBits::eColorAttachment;
    if (EnumHasAnyFlags(desc.usages, ImageUsageFlags::DepthAttachment))
        requiredFeatures |= vk::FormatFeatureFlagBits::eDepthStencilAttachment;
    if (EnumHasAnyFlags(desc.usages, ImageUsageFlags::Upload | ImageUsageFlags::CopyDestination))
        requiredFeatures |= vk::FormatFeatureFlagBits::eTransferDst;
    if (EnumHasAnyFlags(desc.usages, ImageUsageFlags::CopySource))
        requiredFeatures |= vk::FormatFeatureFlagBits::eTransferSrc;
    if (desc.filter == TextureFilter::Linear && EnumHasAnyFlags(desc.usages, ImageUsageFlags::Sampled))
        requiredFeatures |= vk::FormatFeatureFlagBits::eSampledImageFilterLinear;

    const vk::FormatFeatureFlags availableFeatures =
        device.GetPhysicalHandle().getFormatProperties(vkFormat).optimalTilingFeatures;
    if ((availableFeatures & requiredFeatures) != requiredFeatures)
        Log::Fatal("{}", std::format(
            "Vulkan format {} does not support all requested texture usages", static_cast<int>(desc.format)));

    const vk::PhysicalDeviceProperties deviceProperties = device.GetPhysicalHandle().getProperties();
    if (desc.width > deviceProperties.limits.maxImageDimension2D ||
        desc.height > deviceProperties.limits.maxImageDimension2D)
        Log::Fatal("Vulkan texture dimensions exceed maxImageDimension2D");
    if (desc.arrayLayers > deviceProperties.limits.maxImageArrayLayers)
        Log::Fatal("Vulkan texture layer count exceeds maxImageArrayLayers");

    vk::SampleCountFlags supportedSamples = vk::SampleCountFlagBits::e1;
    if (EnumHasAnyFlags(desc.usages, ImageUsageFlags::ColorAttachment))
        supportedSamples = deviceProperties.limits.framebufferColorSampleCounts;
    if (EnumHasAnyFlags(desc.usages, ImageUsageFlags::DepthAttachment))
        supportedSamples &= deviceProperties.limits.framebufferDepthSampleCounts;
    if (!(supportedSamples & SampleCountToVulkanType(desc.sampleCount)))
        Log::Fatal("{}", std::format("Vulkan device does not support sample count {} for this texture", desc.sampleCount));

    // 创建 vk::Image
    vk::ImageCreateInfo imageCreateInfo;
    imageCreateInfo.setImageType(vk::ImageType::e2D)
                   .setArrayLayers(desc.arrayLayers)
                   .setMipLevels(desc.mipLevels)
                   .setExtent({desc.width, desc.height, 1})
                   .setFormat(vkFormat)
                   .setTiling(vk::ImageTiling::eOptimal)
                   .setInitialLayout(vk::ImageLayout::eUndefined)
                   .setUsage(usages)
                   .setSamples(SampleCountToVulkanType(desc.sampleCount));
    if (desc.dimension == TextureDimension::TextureCube)
        imageCreateInfo.setFlags(vk::ImageCreateFlagBits::eCubeCompatible);

    image = device.GetHandle().createImage(imageCreateInfo);

    // 查询分配内存信息
    auto requirements = image.getMemoryRequirements();

    uint32 index = 0;
    auto properties = device.GetPhysicalHandle().getMemoryProperties();
    bool foundMemoryType = false;
    for (size_t i = 0; i < properties.memoryTypeCount; i++)
    {
        constexpr vk::MemoryPropertyFlags requested = vk::MemoryPropertyFlagBits::eDeviceLocal;
        const vk::MemoryPropertyFlags available = properties.memoryTypes[i].propertyFlags;
        if (((1u << i) & requirements.memoryTypeBits) && (available & requested) == requested)
        {
            index = i;
            foundMemoryType = true;
            break;
        }
    }
    if (!foundMemoryType)
        Log::Fatal("No Vulkan memory type satisfies all requested texture properties");

    // 分配内存
    vk::MemoryAllocateInfo allocInfo;
    allocInfo.setMemoryTypeIndex(index)
             .setAllocationSize(requirements.size);
    memory = device.GetHandle().allocateMemory(allocInfo);

    // 绑定内存
    image.bindMemory(memory,  0);

    // 创建 ImageView
    vk::ImageViewCreateInfo imageViewCreateInfo;
    vk::ComponentMapping mapping;
    vk::ImageSubresourceRange range;
    range.setBaseMipLevel(0)
            .setLevelCount(desc.mipLevels)
            .setBaseArrayLayer(0)
            .setLayerCount(desc.arrayLayers)
            .setAspectMask(ImageFormatToVulkanImageAspect(desc.format));
    imageViewCreateInfo.setImage(image)
                        .setViewType(ImageViewType(desc.dimension, desc.arrayLayers))
                        .setComponents(mapping)
                        .setFormat(vkFormat)
                        .setSubresourceRange(range);
    imageView = device.GetHandle().createImageView(imageViewCreateInfo);

    if (EnumHasAnyFlags(desc.usages, ImageUsageFlags::Sampled))
    {
        vk::SamplerCreateInfo createInfo;
        createInfo.setMagFilter(FilterTypeToVulkanType(desc.filter))
            .setMinFilter(FilterTypeToVulkanType(desc.filter))
            .setAddressModeU(TextureWrapToVulkanAddressMode(desc.wrap))
            .setAddressModeV(TextureWrapToVulkanAddressMode(desc.wrap))
            .setAddressModeW(TextureWrapToVulkanAddressMode(desc.wrap))
            .setAnisotropyEnable(false)
            .setBorderColor(vk::BorderColor::eFloatOpaqueBlack)
            .setUnnormalizedCoordinates(false)
            .setCompareEnable(false)
            .setMinLod(0.0f)
            .setMaxLod(static_cast<float>(desc.mipLevels - 1))
            .setMipmapMode(desc.filter == TextureFilter::Nearest
                               ? vk::SamplerMipmapMode::eNearest
                               : vk::SamplerMipmapMode::eLinear);
        sampler = device.GetHandle().createSampler(createInfo);
    }

    if (data)
    {
        auto gfxContext = static_cast<VulkanGraphicsContext *>(cmdList.GetGraphicsContext());
        
        gfxContext->ResourceBarrier(
            {RHITextureBarrier{this, RHITextureState::Undefined(), RHITextureState::TransferDestination()}}, {});

        // 传输数据
        InternalVulkanBufferDesc stagingBufferDesc
        {
            .size = data.Size<uint8>(),
            .usage = vk::BufferUsageFlagBits::eTransferSrc,
            .property = vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        };
        auto vkBuffer = CreateScope<InternalVulkanBuffer>(stagingBufferDesc, device);

        void *map = vkBuffer->memory.mapMemory(0, data.Size<uint8_t>());
        memcpy(map, data.Data<uint8_t>(), data.Size<uint8_t>());
        vkBuffer->memory.unmapMemory();

        auto cmdBuf = gfxContext->GetCommandBuffer();

        vk::BufferImageCopy region;
        vk::ImageSubresourceLayers subsource;
        subsource.setAspectMask(vk::ImageAspectFlagBits::eColor)
                 .setBaseArrayLayer(0)
                 .setMipLevel(0)
                 .setLayerCount(1);
        region.setBufferImageHeight(0)
              .setBufferOffset(0)
              .setImageOffset(0)
              .setImageExtent({desc.width, desc.height, 1})
              .setBufferRowLength(0)
              .setImageSubresource(subsource);

        cmdBuf->GetHandle().copyBufferToImage(vkBuffer->buffer, image, vk::ImageLayout::eTransferDstOptimal, region);

        gfxContext->ResourceBarrier(
            {RHITextureBarrier{this, RHITextureState::TransferDestination(), desc.initialState}}, {});

        cmdList.SubmitAndWaitIdle();
    }
    else if (desc.initialState.layout != ImageLayout::Undefined)
    {
        auto *gfxContext = static_cast<VulkanGraphicsContext *>(cmdList.GetGraphicsContext());
        gfxContext->ResourceBarrier(
            {RHITextureBarrier{this, RHITextureState::Undefined(), desc.initialState}}, {});
    }
}

VulkanTexture::~VulkanTexture()
{
    device.GetRenderPassManager().OnDestroyTexture(this);
}

VulkanTextureView::VulkanTextureView(VulkanTexture *ownerTexture,
                                     const RHITextureViewDesc &viewDesc,
                                     VulkanDevice &device)
    : VulkanTextureBase(MakeViewDesc(ownerTexture, viewDesc)), owner(ownerTexture),
      imageView(nullptr),
      subresources(ResolveTextureSubresourceRange(ownerTexture->GetDesc(), viewDesc)), device(device)
{
    const uint32 mipCount = desc.mipLevels;
    const uint32 layerCount = desc.arrayLayers;
    if (desc.dimension == TextureDimension::TextureCube && layerCount > 6 &&
        !device.GetPhysicalHandle().getFeatures().imageCubeArray)
        Log::Fatal("Vulkan device does not support cube-array views");
    subresources.mipLevelCount = mipCount;
    subresources.arrayLayerCount = layerCount;
    vk::ImageSubresourceRange range;
    range.setBaseMipLevel(subresources.baseMipLevel)
         .setLevelCount(mipCount)
         .setBaseArrayLayer(subresources.baseArrayLayer)
         .setLayerCount(layerCount)
         .setAspectMask(ImageFormatToVulkanImageAspect(desc.format));
    vk::ImageViewCreateInfo createInfo;
    createInfo.setImage(ownerTexture->GetLowLevelImage())
              .setViewType(ImageViewType(desc.dimension, layerCount))
              .setFormat(ImageFormatToVulkanType(desc.format))
              .setSubresourceRange(range);
    imageView = device.GetHandle().createImageView(createInfo);
}

VulkanTextureView::~VulkanTextureView()
{
    device.GetRenderPassManager().OnDestroyTexture(this);
}

}
