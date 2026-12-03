#pragma once
#include "Function/RHI/RHIResources.h"

namespace Zafkiel
{
class ShadowPass;

struct ShadingPassResources
{
    RHITexture *position = nullptr;
    RHITexture *normal = nullptr;
    RHITexture *albedo = nullptr;
    RHITexture *metalness = nullptr;
    RHITexture *roughness = nullptr;
    RHITexture *shadowMap = nullptr;
    RHITexture *output = nullptr;
};

class ShadingPass
{
  public:
    explicit ShadingPass(ShadowPass *shadowPass);

    Ref<RHIGraphicsPipeline> pipeline;

    Ref<RHIVertexShader> vertexShader;
    Ref<RHIFragmentShader> fragmentShader;

    Ref<RHIBuffer> vertexBuffer;
    Ref<RHIBuffer> indexBuffer;

    ShadowPass *shadowPass;

    static RHITextureDesc GetOutputDesc(uint32 width, uint32 height);
    void Render(const ShadingPassResources &resources);
};

}
