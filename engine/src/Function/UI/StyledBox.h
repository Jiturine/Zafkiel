#pragma once

#include "Function/UI/CompoundWidget.h"
#include "Function/UI/Style.h"

namespace Zafkiel
{

class StyledBox : public CompoundWidget
{
  public:
    void Construct(std::string styleName = "Box", Ref<Theme> theme = nullptr);

    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElementList,
                                WidgetGeometryList &widgetGeometryList, uint32 layerId) override;
    void ArrangeChildren(WidgetGeometry geometry, std::vector<ArrangedWidget> &arrangedChildren) const override;
    vec2 GetDesiredSize() const override;

    StyledBox *SetStyleName(std::string name);
    StyledBox *SetStyle(BoxStyle style);
    StyledBox *ClearStyleOverride();
    const BoxStyle *GetResolvedStyle() const;

  private:
    Padding GetContentPadding() const;

    std::string styleName = "Box";
    BoxStyle styleOverride;
    bool hasStyleOverride = false;
};

}
