#pragma once

#include "Function/UI/Style.h"
#include "Function/UI/TextLayout.h"
#include "Function/UI/Widget.h"

namespace Zafkiel
{

class StyledText : public Widget
{
  public:
    void Construct(std::string text, std::string styleName = "Text", Ref<Theme> theme = nullptr);

    void SetText(std::string text);
    const std::string &GetText() const { return textLayout.GetText(); }

    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElementList,
                                WidgetGeometryList &widgetGeometryList, uint32 layerId) override;
    vec2 GetDesiredSize() const override;

    StyledText *SetStyleName(std::string name);
    StyledText *SetStyle(TextStyle style);
    StyledText *ClearStyleOverride();
    const TextStyle *GetResolvedStyle() const;

  private:
    const TextStyle &ResolveStyleOrDefault() const;
    void ApplyStyle(const TextStyle &style, float availableWidth) const;

    std::string styleName = "Text";
    TextStyle styleOverride;
    bool hasStyleOverride = false;
    mutable TextLayout textLayout;
};

}
