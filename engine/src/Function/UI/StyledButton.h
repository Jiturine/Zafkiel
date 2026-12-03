#pragma once

#include "Function/UI/Button.h"
#include "Function/UI/Style.h"
#include "Function/UI/Theme.h"

namespace Zafkiel
{

class StyledButton : public Button
{
  public:
    void Construct(ButtonClickMethod clickMethod = ButtonClickMethod::DownAndUp,
                   Ref<Theme> theme = nullptr, std::string styleName = "Button");

    uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList,
                                WidgetGeometryList &widgetGeometryList, uint32 layerId) override;
    void ArrangeChildren(WidgetGeometry allocatedGeometry, std::vector<ArrangedWidget> &arrangedChildren) const override;
    vec2 GetDesiredSize() const override;

    Reply OnMouseEnter(WidgetGeometry geometry, PointerEvent &event) override;
    Reply OnMouseLeave(WidgetGeometry geometry, PointerEvent &event) override;

    StyledButton *SetTheme(Ref<Theme> inTheme) override;
    StyledButton *SetStyleName(std::string inStyleName);
    StyledButton *SetStyle(ButtonStyle inStyle);
    StyledButton *ClearStyleOverride();

    const ButtonStyle *GetResolvedStyle() const;
    const Brush &GetCurrentBrush() const;
    bool IsHovered() const { return isHovered; }

  private:
    Padding GetCurrentPadding() const;

    std::string styleName = "Button";
    ButtonStyle styleOverride;
    bool hasStyleOverride = false;
    bool isHovered = false;
};

}
