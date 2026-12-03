#pragma once
#include <vulkan/vulkan_raii.hpp>
#include "Function/RHI/RHIResources.h"
#include "Core/Base/Crc.h"

namespace Zafkiel
{

class VulkanDevice;

vk::ClearValue ClearValueToVulkanType(ClearValue value, AttachmentType attachType, ImageFormat attachFormat);

struct VulkanRenderPassCompatibleHashStruct
{
    VulkanRenderPassCompatibleHashStruct()
    {
        memset(this, 0, sizeof(VulkanRenderPassCompatibleHashStruct));
    };
    uint8 attachmentCount;
    uint8 sampleCount;
    ImageFormat formats[MaxRenderTargets];

    bool operator==(const VulkanRenderPassCompatibleHashStruct &) const = default;
};

struct VulkanRenderPassFullHashStruct
{
    VulkanRenderPassFullHashStruct()
    {
        memset(this, 0, sizeof(VulkanRenderPassFullHashStruct));
    };
    uint8 attachmentCount;
    uint8 sampleCount;
    ImageFormat formats[MaxRenderTargets];
    RHILoadOp loadOps[MaxRenderTargets];
    RHIStoreOp storeOps[MaxRenderTargets];

    bool operator==(const VulkanRenderPassFullHashStruct &) const = default;
};

template <typename T>
struct VulkanRenderPassKeyHash
{
    size_t operator()(const T &value) const { return Crc::MemCrc32(value); }
};

struct VulkanRenderTargetInfo
{
    // 仅用于 VulkanPipeline 创建时传入的 RenderPass，提供兼容性，录制命令时并不使用
    VulkanRenderTargetInfo(const RenderTargetDesc &renderPassInfo);

    // 实际 BeginRenderPass 时使用的
    VulkanRenderTargetInfo(const RHIRenderPassInfo &renderPassInfo);

    VulkanRenderPassCompatibleHashStruct compatibleKey;
    VulkanRenderPassFullHashStruct fullKey;
  
    struct ColorAttachmentInfo
    {
        ImageFormat format;
        RHILoadOp loadOp;
        RHIStoreOp storeOp;
    };
  
    struct DepthStencilAttachmentInfo
    {
        ImageFormat format;
        RHILoadOp loadOp;
        RHIStoreOp storeOp;
    };
  
    std::vector<ColorAttachmentInfo> colorAttachmentInfos;
    std::optional<DepthStencilAttachmentInfo> depthStencilAttachmentInfo;
    uint32 attachmentCount;
    uint32 sampleCount;
};

class VulkanRenderPass
{
  public:
    VulkanRenderPass(const VulkanRenderTargetInfo &renderTargetInfo, VulkanDevice &device);
  
    vk::raii::RenderPass &GetHandle() { return handle; }

  private:
    vk::raii::RenderPass handle;
};

class VulkanTexture;
class VulkanTextureBase;

class VulkanFrameBuffer 
{
  public:
    VulkanFrameBuffer(const RHIRenderPassInfo &renderPassInfo, const VulkanRenderTargetInfo &renderTargetInfo, VulkanRenderPass &renderPass, VulkanDevice &device);
  
    bool Matches(const RHIRenderPassInfo &renderPassInfo);

    bool ContainTexture(VulkanTextureBase *texture) const;
  
    vk::raii::Framebuffer &GetHandle() { return handle; }
  
    uint32 GetWidth() const { return width; }

    uint32 GetHeight() const { return height; }
    
  private:
    vk::raii::Framebuffer handle;
    std::vector<vk::ImageView> colorAttachments;
    std::optional<vk::ImageView> depthStencilAttachment;

    uint32 width;
    uint32 height;
};

class VulkanRenderPassManager
{
  public:
    VulkanRenderPassManager(VulkanDevice &device)
        : device(device) {}

    VulkanFrameBuffer *GetOrCreateFrameBuffer(const VulkanRenderTargetInfo &renderTargetInfo, const RHIRenderPassInfo &renderPassInfo, VulkanRenderPass &renderPass);

    VulkanRenderPass *GetOrCreateRenderPass(const VulkanRenderTargetInfo &renderTargetInfo);

    void OnDestroyTexture(VulkanTextureBase *texture);

    // 交换链重建后，所有引用旧图像视图的帧缓冲都会失效。
    // 清空全部帧缓冲变体虽然偏保守，但重建并不频繁，也能确保销毁顺序明确。
    void ClearFrameBuffers();
  
  private:
    VulkanDevice &device;

    std::unordered_map<VulkanRenderPassFullHashStruct, Scope<VulkanRenderPass>,
                       VulkanRenderPassKeyHash<VulkanRenderPassFullHashStruct>> renderPasses;
  
    using FrameBufferList = std::vector<Scope<VulkanFrameBuffer>>; // 同个RenderTargetLayout的所有FrameBuffer
    std::unordered_map<VulkanRenderPassCompatibleHashStruct, FrameBufferList,
                       VulkanRenderPassKeyHash<VulkanRenderPassCompatibleHashStruct>> frameBuffers;
};


}
