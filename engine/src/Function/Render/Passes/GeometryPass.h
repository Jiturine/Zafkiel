#pragma once
#include "Function/Render/RenderData.h"
#include "Function/RHI/RHIResources.h"

namespace Zafkiel
{

struct GeometryPassTargets
{
    RHITexture *position = nullptr;
    RHITexture *normal = nullptr;
    RHITexture *albedo = nullptr;
    RHITexture *metalness = nullptr;
    RHITexture *roughness = nullptr;
    RHITexture *entityID = nullptr;
    RHITexture *depth = nullptr;
    RHITexture *motion = nullptr;
};

struct GeometryPassTargetDescs
{
    RHITextureDesc position;
    RHITextureDesc normal;
    RHITextureDesc albedo;
    RHITextureDesc metalness;
    RHITextureDesc roughness;
    RHITextureDesc entityID;
    RHITextureDesc depth;
    RHITextureDesc motion;
};

class GeometryPass
{
  public:
    GeometryPass();

    Ref<RHIGraphicsPipeline> pbrPipeline;

    Ref<RHIVertexShader> vertexShader;
    Ref<RHIFragmentShader> fragmentShader;

    Ref<RHITexture> defaultWhiteTexture;
    Ref<RHITexture> defaultBlackTexture;
    Ref<RHITexture> defaultNormalTexture;

    static GeometryPassTargetDescs GetTargetDescs(uint32 width, uint32 height);
    void PrepareResources(const RenderFrameData &frameData);
    void Render(const RenderFrameData &frameData, const GeometryPassTargets &targets);
};

}
