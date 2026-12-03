#pragma once
#include "Function/RHI/RHIResources.h"

namespace Zafkiel
{
class PostProcessingPass
{
  public:
    PostProcessingPass();

    void Render(RHITexture *input, RHITexture *output);
    static RHITextureDesc GetOutputDesc(uint32 width, uint32 height);

    Ref<RHIComputePipeline> pipeline;
    Ref<RHIComputeShader> computeShader;

};

}
