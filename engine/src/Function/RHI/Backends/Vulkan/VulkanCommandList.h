#pragma once
#include "Function/RHI/RHICommandList.h"
#include "Function/RHI/Backends/Vulkan/VulkanSubmission.h"

namespace Zafkiel
{

class VulkanDevice;
class VulkanFrameBuffer;
class VulkanRenderPass;
class VulkanGraphicsPipeline;
class VulkanComputePipeline;
class VulkanRHI;
class VulkanTextureBase;
class VulkanViewport;

vk::PipelineStageFlags RHIPipelineStageToVulkanType(RHIPipelineStage stages);

vk::AccessFlags RHIAccessFlagsToVulkanType(RHIAccessFlags access);

class VulkanCommandContext
{
  public:
    VulkanCommandContext(VulkanQueue &queue, VulkanDevice &device);

    VulkanPayload *GetPayload(VulkanPayloadPhase phase);

    void NewPayload();

    void EndPayload();

    VulkanCommandBuffer *GetCommandBuffer();
  
    void PrepareNewCommandBuffer(VulkanPayload *payload);

  protected:
    Scope<VulkanCommandPool> commandPool;

    VulkanQueue &queue;

    VulkanDevice &device;

    std::vector<Scope<VulkanPayload>> payloads;

    VulkanPayloadPhase currentPhase;
};

class VulkanGraphicsContext : public RHIGraphicsContext, public VulkanCommandContext
{
  public:
    VulkanGraphicsContext(VulkanQueue &queue, VulkanDevice &device)
        : VulkanCommandContext(queue, device) {}

    virtual void WriteBuffer(RHIBuffer *buffer, Buffer data) override;

    virtual void UpdateUniformBuffer(RHIBuffer *uniformBuffer, Buffer data) override;

    virtual void UpdateTexture2D(RHITexture *texture, const RHITextureUpdateRegion &region, Buffer data) override;

    virtual void CopyTextureToBuffer(RHITexture *texture, RHIBuffer *buffer,
                                     const RHITextureToBufferCopyRegion &region) override;

    virtual ScopedBuffer ReadBuffer(RHIBuffer *buffer, uint32 offset, uint32 size) override;

    virtual void ResourceBarrier(const std::vector<RHITextureBarrier> &textureBarriers,
                                 const std::vector<RHIBufferBarrier> &bufferBarriers) override;
  
    virtual void BeginRenderPass(const RHIRenderPassInfo &renderPassInfo) override;

    virtual void EndRenderPass() override;

    virtual void BindGraphicsPipeline(RHIGraphicsPipeline *pipeline) override;

    virtual void BindComputePipeline(RHIComputePipeline *pipeline) override;

    virtual void DrawIndexed(RHIBuffer *vertexBuffer, RHIBuffer *indexBuffer, uint32 indexCount = 0) override;

    virtual void Dispatch(uint32 groupCountX, uint32 groupCountY, uint32 groupCountZ) override;

    virtual void SetStaticUniformBuffer(const std::string &name, RHIBuffer *uniformBuffer) override;

    virtual void SetScissorRect(const RHIScissorRect &rect) override;

    virtual void Present(RHIViewport *viewport) override;

    virtual void Finalize() override;
    
    virtual RHISubmitResult Submit() override;

  private:
    void ApplyStaticUniformBuffers(RHIShader *shader);

    std::unordered_map<std::string, RHIBuffer *> staticUniformBuffers;

    Scope<RHIRenderPassInfo> currentRenderPassInfo;
    VulkanRenderPass *currentRenderPass = nullptr;
    VulkanFrameBuffer *currentFrameBuffer = nullptr;
    VulkanGraphicsPipeline *currentGraphicsPipeline = nullptr;
    VulkanComputePipeline *currentComputePipeline = nullptr;
};

}
