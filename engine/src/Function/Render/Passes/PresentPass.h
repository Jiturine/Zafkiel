#pragma once
#include "Function/RHI/RHIResources.h"

namespace Zafkiel
{

// 只把场景颜色画到窗口目标，不做色调映射，不依赖任何 UI 系统。
class PresentPass
{
  public:
    explicit PresentPass(ImageFormat outputFormat);
    void Render(RHITexture *sceneColor, RHITexture *backBuffer);

  private:
    Ref<RHIVertexShader> vertexShader;
    Ref<RHIFragmentShader> fragmentShader;
    Ref<RHIGraphicsPipeline> pipeline;
    Ref<RHIBuffer> vertices, indices;
};

}
