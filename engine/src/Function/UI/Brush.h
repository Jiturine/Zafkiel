#pragma once

#include "Function/RHI/RHIResources.h"
#include "Function/UI/Widget.h"

namespace Zafkiel
{

class DrawElementList;

enum class BrushDrawType
{
    None,
    Solid,
    Image,
};

// A brush describes how a rectangular piece of UI is painted. It deliberately
// contains no widget state or theme lookup logic.
struct Brush
{
    BrushDrawType drawType = BrushDrawType::None;
    vec4 tint = vec4(1.0f);
    Ref<RHITexture> texture;

    static Brush None() { return {}; }

    static Brush Solid(vec4 color)
    {
        return {.drawType = BrushDrawType::Solid, .tint = color};
    }

    static Brush Image(Ref<RHITexture> texture, vec4 tint = vec4(1.0f))
    {
        return {.drawType = BrushDrawType::Image, .tint = tint, .texture = MoveTemp(texture)};
    }

    bool IsDrawable() const
    {
        return drawType == BrushDrawType::Solid || (drawType == BrushDrawType::Image && texture);
    }

    void Draw(DrawElementList &drawElementList, uint32 layerId, WidgetGeometry geometry) const;
};

}
