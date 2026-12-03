#pragma once
#include "Function/RHI/RHICommandList.h"
#include <glad/glad.h>
#include <deque>

namespace Zafkiel
{

class OpenGLRHI;
class OpenGLFrameBuffer;
class OpenGLGraphicsPipeline;
class OpenGLComputePipeline;
class OpenGLViewport;

class OpenGLGraphicsContext : public RHIGraphicsContext
{
  public:
    OpenGLGraphicsContext(OpenGLRHI &rhi) : rhi(rhi) {}

    virtual ~OpenGLGraphicsContext();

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

    virtual void Finalize() override {}

    virtual RHISubmitResult Submit() override;

    RHISubmissionId GetLastSubmittedSubmission() const { return lastSubmittedSubmission; }
    RHISubmissionId GetCompletedSubmission() const;
    void WaitForSubmission(RHISubmissionId submission) const;

  private:
    void ApplyStaticUniformBuffers(RHIShader *shader);
    void PollCompletedSubmissions() const;

    OpenGLRHI &rhi;

    OpenGLViewport *currentViewport = nullptr;

    OpenGLFrameBuffer *currentFrameBuffer = nullptr;

    OpenGLGraphicsPipeline *currentPipeline = nullptr;
    OpenGLComputePipeline *currentComputePipeline = nullptr;

    std::unordered_map<std::string, RHIBuffer *> staticUniformBuffers;

    RHISubmissionId lastSubmittedSubmission = 0;
    mutable RHISubmissionId completedSubmission = 0;

    struct PendingSubmission
    {
        RHISubmissionId submission;
        GLsync fence;
    };
    mutable std::deque<PendingSubmission> pendingSubmissions;

    GLuint drawVertexArray = 0;
    std::vector<uint32> enabledVertexAttributes;
};

}
