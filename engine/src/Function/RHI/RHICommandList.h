#pragma once
#include "Function/RHI/RHIResources.h"
#include <deque>
#include <unordered_set>

namespace Zafkiel
{
class RHI;

struct RHIScissorRect
{
    int32 x = 0;
    int32 y = 0;
    uint32 width = 0;
    uint32 height = 0;
};

class RHICommandContext
{
  public:
    virtual PipelineType GetPipelineType() const = 0;

    virtual void ResourceBarrier(const std::vector<RHITextureBarrier> &textureBarriers,
                                 const std::vector<RHIBufferBarrier> &bufferBarriers) = 0;
};

class RHIGraphicsContext : public RHICommandContext
{
  public:
    virtual PipelineType GetPipelineType() const override
    {
        return PipelineType::Graphics;
    }  

    virtual void WriteBuffer(RHIBuffer *buffer, Buffer data) = 0;
    
    virtual void UpdateUniformBuffer(RHIBuffer *uniformBuffer, Buffer data) = 0;

    virtual void UpdateTexture2D(RHITexture *texture, const RHITextureUpdateRegion &region, Buffer data) = 0;

    virtual void CopyTextureToBuffer(RHITexture *texture, RHIBuffer *buffer,
                                     const RHITextureToBufferCopyRegion &region) = 0;

    virtual ScopedBuffer ReadBuffer(RHIBuffer *buffer, uint32 offset, uint32 size) = 0;
    
    virtual void BeginRenderPass(const RHIRenderPassInfo &renderPassInfo) = 0;

    virtual void EndRenderPass() = 0;

    virtual void BindGraphicsPipeline(RHIGraphicsPipeline *pipeline) = 0;

    virtual void BindComputePipeline(RHIComputePipeline *pipeline) = 0;

    virtual void DrawIndexed(RHIBuffer *vertexBuffer, RHIBuffer *indexBuffer, uint32 indexCount = 0) = 0;

    virtual void Dispatch(uint32 groupCountX, uint32 groupCountY, uint32 groupCountZ) = 0;

    virtual void SetStaticUniformBuffer(const std::string &name, RHIBuffer *uniformBuffer) = 0;

    virtual void SetScissorRect(const RHIScissorRect &rect) = 0;

    virtual void Present(RHIViewport *viewport) = 0;

    virtual void Finalize() = 0;

    virtual RHISubmitResult Submit() = 0;
};

class RHICommandList
{
  public:
    RHICommandList(RHIGraphicsContext *graphicsContext, RHI &rhi)
        : graphicsContext(graphicsContext), rhi(rhi) {}

    template <typename T>
    void EnqueueLambda(T &&lambda)
    {
        if (IsImmediate())
        {
            lambda(*this);
        }
        else 
        {
            list.push_back(std::forward<T>(lambda));
        }
    }
    
    virtual bool IsImmediate() const = 0;
    
    virtual void SubmitAndWaitIdle() = 0;
    
    virtual RHISubmitResult Submit() = 0;

    RHIGraphicsContext *GetGraphicsContext()
    {
        return graphicsContext;
    }
    
  protected:
    std::vector<std::function<void(RHICommandList &)>> list;
  
    RHIGraphicsContext *graphicsContext;
  
    // RHIComputeContext *computeContext;
    
    RHI &rhi;
};

class RHICommandListImmediate : public RHICommandList
{
  public:
    RHICommandListImmediate(RHIGraphicsContext *graphicsContext, RHI &rhi)
        : RHICommandList(graphicsContext, rhi) {}

    virtual bool IsImmediate() const override { return true; }
  
    virtual RHISubmitResult Submit() override;

    virtual void SubmitAndWaitIdle() override;

    // 保留录制命令引用的资源，直到使用它们的 GPU 提交完成后再释放。
    void RetainForSubmission(Ref<RHIResource> resource);
    void DeferRelease(std::function<void()> release);
    void CollectCompletedResources();
  
    Ref<RHIBuffer> CreateBuffer(const RHIBufferDesc &desc, const void *data = nullptr);

    Ref<RHITexture> CreateTexture(const RHITextureDesc &desc, Buffer data = nullptr);

    Ref<RHITexture> CreateTextureView(RHITexture *texture, const RHITextureViewDesc &desc);
    
    void WriteBuffer(RHIBuffer *buffer, Buffer data);
    
    void UpdateUniformBuffer(RHIBuffer *uniformBuffer, Buffer data);

    void UpdateTexture2D(RHITexture *texture, const RHITextureUpdateRegion &region, Buffer data);

    void CopyTextureToBuffer(RHITexture *texture, RHIBuffer *buffer,
                             const RHITextureToBufferCopyRegion &region);

    ScopedBuffer ReadBuffer(RHIBuffer *buffer, uint32 offset, uint32 size);

    void ResourceBarrier(const std::vector<RHITextureBarrier> &textureBarriers,
                         const std::vector<RHIBufferBarrier> &bufferBarriers = {});
  
    void BeginRenderPass(const RHIRenderPassInfo &renderPassInfo);

    void EndRenderPass();
  
    void BindGraphicsPipeline(RHIGraphicsPipeline *pipeline);

    void BindComputePipeline(RHIComputePipeline *pipeline);
  
    void DrawIndexed(RHIBuffer *vertexBuffer, RHIBuffer *indexBuffer, uint32 indexCount = 0);

    void Dispatch(uint32 groupCountX, uint32 groupCountY = 1, uint32 groupCountZ = 1);

    void SetStaticUniformBuffer(const std::string &name, RHIBuffer *uniformBuffer);

    void SetScissorRect(const RHIScissorRect &rect);

    void Present(RHIViewport *viewport);

    void FinalizeContext();
  private:
    struct RetainedBatch
    {
        RHISubmissionId submission;
        std::vector<std::function<void()>> releases;
    };
    std::vector<std::function<void()>> pendingReleases;
    std::unordered_set<RHIResource *> pendingRetainedResources;
    std::deque<RetainedBatch> retainedBatches;
};

inline Scope<RHICommandListImmediate> GlobalRHICmdList;

}
