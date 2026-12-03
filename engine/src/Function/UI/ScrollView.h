#pragma once
#include "Function/UI/CompoundWidget.h"

namespace Zafkiel
{

class ScrollView : public CompoundWidget
{
  public:
    void Construct();

    virtual uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList,
                                        WidgetGeometryList &widgetGeometryList, uint32 layerId) override;

    virtual void ArrangeChildren(WidgetGeometry allocatedGeometry,
                                 std::vector<ArrangedWidget> &arrangedChildren) const override;

    virtual Reply OnMouseWheel(WidgetGeometry widgetGeometry, PointerEvent &event) override;

    virtual vec2 GetDesiredSize() const override;

    ScrollView *SetScrollOffset(float offset)
    {
        scrollOffset = std::max(0.0f, offset);
        return this;
    }

    float GetScrollOffset() const { return scrollOffset; }

    ScrollView *SetWheelScrollAmount(float amount)
    {
        wheelScrollAmount = std::max(0.0f, amount);
        return this;
    }

  private:
    float GetMaximumScrollOffset(WidgetGeometry allocatedGeometry) const;

    float GetEffectiveScrollOffset(WidgetGeometry allocatedGeometry) const;

    mutable float scrollOffset = 0.0f;

    float wheelScrollAmount = 40.0f;
};

}
