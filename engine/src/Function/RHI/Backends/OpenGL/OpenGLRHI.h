#pragma once
#include <glad/glad.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include "Platform/PlatformWindow/PlatformWindow.h"
#include "Function/RHI/RHI.h"
#include "Function/RHI/Backends/OpenGL/OpenGLCommandList.h"
#include "Function/RHI/Backends/OpenGL/OpenGLFrameBuffer.h"

namespace Zafkiel
{

class OpenGLRHI final : public RHI
{
  public:
    OpenGLRHI();

    ~OpenGLRHI();

    virtual RHIGraphicsContext *GetGraphicsContext() override { return graphicsContext.get(); }

    virtual GraphicsAPI GetAPI() const override { return GraphicsAPI::OpenGL; }
  
    virtual Ref<RHIBuffer> CreateBuffer(RHICommandList &RHICmdList, const RHIBufferDesc &desc, const void *data = nullptr) override;
  
    virtual Ref<RHITexture> CreateTexture(RHICommandList &RHICmdList, const RHITextureDesc &desc, Buffer data = nullptr) override;

    Ref<RHITexture> CreateTextureView(RHITexture *texture, const RHITextureViewDesc &desc) override;

    virtual Ref<RHIGraphicsPipeline> CreateGraphicsPipeline(const RHIGraphicsPipelineDesc &desc) override;

    virtual Ref<RHIComputePipeline> CreateComputePipeline(const RHIComputePipelineDesc &desc) override;

    virtual Ref<RHIVertexShader> CreateVertexShader(const Path &path) override;

    virtual Ref<RHIFragmentShader> CreateFragmentShader(const Path &path) override;

    virtual Ref<RHIComputeShader> CreateComputeShader(const Path &path) override;

    virtual Ref<RHIViewport> CreateViewport(PlatformWindow *window) override;

    virtual Ref<DynamicUniformBufferContent> CreateDynamicUniformBufferContent(uint32 maxSize, const ShaderReflection::UniformBlock *uniformBlock) override;
  
    virtual void WaitIdle() override
    {
        graphicsContext->WaitForSubmission(graphicsContext->GetLastSubmittedSubmission());
    }

    virtual RHISubmissionId GetLastSubmittedSubmission() const override
    {
        return graphicsContext->GetLastSubmittedSubmission();
    }

    virtual RHISubmissionId GetCompletedSubmission() const override
    {
        return graphicsContext->GetCompletedSubmission();
    }

    virtual void WaitForSubmission(RHISubmissionId submission) override
    {
        graphicsContext->WaitForSubmission(submission);
    }

    const SDL_GLContext &GetGLContext() const { return glContext; }

    OpenGLFrameBufferManager &GetFrameBufferManager() { return *frameBufferManager.get(); }


  private:
    SDL_Window *dummyWindow = nullptr;

    SDL_GLContext glContext = nullptr; // 主 context

    Scope<OpenGLGraphicsContext> graphicsContext; 

    Scope<OpenGLFrameBufferManager> frameBufferManager;
};

}
