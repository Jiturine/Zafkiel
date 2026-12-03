#pragma once
#include "Function/RHI/RHIResources.h"

namespace Zafkiel
{
// 持久纹理存储，与附件绑定和帧缓冲对象无关。
// 仅限渲染线程使用；替换存储前，所有使用都必须通过 RHI/RG 录制，以便保活到提交完成。
class RenderTarget
{
  public:
    bool Update(const RHITextureDesc &desc);
    const Ref<RHITexture> &GetTexture() const
    {
        return texture;
    }
    Ref<RHITexture> GetView(const RHITextureViewDesc &desc);

  private:
    struct View
    {
        RHITextureViewDesc desc;
        Ref<RHITexture> texture;
    };
    Ref<RHITexture> texture;
    std::vector<View> views;
};
}
