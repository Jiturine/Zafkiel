#include "Function/UI/Brush.h"

#include "Function/UI/DrawElementList.h"

namespace Zafkiel
{

void Brush::Draw(DrawElementList &drawElementList, uint32 layerId, WidgetGeometry geometry) const
{
    if (!IsDrawable())
        return;

    drawElementList.AddQuad(
        layerId,
        geometry.position,
        geometry.position + geometry.size,
        tint,
        drawType == BrushDrawType::Image ? texture.get() : nullptr);
}

}
