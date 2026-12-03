#pragma once

#include "Function/UI/CheckBox.h"
#include "Function/UI/Style.h"
#include "Function/UI/Theme.h"

namespace Zafkiel
{

class StyledCheckBox : public CheckBox
{
  public:
    void Construct(CheckBoxState initialState = CheckBoxState::Unchecked,
                   Ref<Theme> theme = nullptr, std::string styleName = "CheckBox");

    uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList,
                                WidgetGeometryList &widgetGeometryList, uint32 layerId) override;
    void ArrangeChildren(WidgetGeometry allocatedGeometry,
                         std::vector<ArrangedWidget> &arrangedChildren) const override;
    vec2 GetDesiredSize() const override;

    Reply OnMouseEnter(WidgetGeometry geometry, PointerEvent &event) override;
    Reply OnMouseLeave(WidgetGeometry geometry, PointerEvent &event) override;

    StyledCheckBox *SetTheme(Ref<Theme> inTheme) override;
    StyledCheckBox *SetStyleName(std::string inStyleName);
    StyledCheckBox *SetStyle(CheckBoxStyle inStyle);
    StyledCheckBox *ClearStyleOverride();

    const CheckBoxStyle *GetResolvedStyle() const;
    const Brush &GetCurrentIndicatorBrush() const;
    WidgetGeometry GetIndicatorGeometry(WidgetGeometry allocatedGeometry) const;

  private:
    std::string styleName = "CheckBox";
    CheckBoxStyle styleOverride;
    bool hasStyleOverride = false;
    bool isHovered = false;
};

}
