#pragma once
#include "Function/RHI/RHIResources.h"
#include "Function/Render/RenderData.h"
#include "Function/RHI/SubmissionBufferPool.h"

namespace Zafkiel
{

class ShadowPass
{
  public:
    ShadowPass();
    void Render(const RenderFrameData &frameData, RHITexture *target);
    void OnSubmitted(RHISubmissionId submission);
    static RHITextureDesc GetTargetDesc();
    RHIBuffer *GetUniformBuffer() const { return currentUniformBuffer.get(); }

    Ref<RHIGraphicsPipeline> pipeline;

    Ref<RHIVertexShader> vertexShader;

    Ref<RHIFragmentShader> fragmentShader;
    Ref<RHITexture> defaultWhiteTexture;

    Scope<SubmissionBufferPool> uniformBufferPool;
    Ref<RHIBuffer> currentUniformBuffer;

    Ref<UniformBufferContent> uShadowContent;

    mat4 lightViewProj;
};

}
