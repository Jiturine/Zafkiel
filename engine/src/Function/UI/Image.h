#pragma once
#include "Function/UI/Widget.h"
#include "Function/RHI/RHIResources.h" // TODO: 不应该向UI暴露RHI层

namespace Zafkiel 
{

class Image : public Widget
{
  public:
    void Construct(Ref<RHITexture> texture = nullptr, vec4 color = vec4(1.0f))
    {
        this->texture = MoveTemp(texture);
        this->color = color;
    }

    Image *SetTexture(Ref<RHITexture> inTexture)
    {
        texture = MoveTemp(inTexture);
        return this;
    }

    Ref<RHITexture> GetTexture() const { return texture; }

    Image *SetColor(vec4 inColor)
    {
        color = inColor;
        return this;
    }

    // Render targets and decoded image assets currently use opposite vertical
    // sampling origins. Keep that conversion explicit at the presentation edge.
    Image *SetFlipTextureY(bool flip)
    {
        flipTextureY = flip;
        return this;
    }

    [[nodiscard]] vec2 MapDisplayUVToTextureUV(vec2 displayUV) const
    {
        if (flipTextureY)
            displayUV.y = 1.0f - displayUV.y;
        return displayUV;
    }

    virtual vec2 GetDesiredSize() const override;

    virtual uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) override;

  private:
    Ref<RHITexture> texture;

    vec4 color = vec4(1.0f);
    bool flipTextureY = false;
};

}
