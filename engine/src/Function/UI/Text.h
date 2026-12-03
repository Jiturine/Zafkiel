#pragma once
#include "Function/UI/TextLayout.h"
#include "Function/UI/Widget.h"

namespace Zafkiel
{

class Text : public Widget
{
  public:
    void Construct(const std::string &text, Ref<Font> font, float fontSize, vec3 color, bool wrap = false, float wrapWidth = 100.0f)
    {
        this->font = font;
        this->fontSize = fontSize;
        this->color = color;
        this->wrapWidth = wrapWidth;
        textLayout.SetText(text);
        textLayout.SetFont(font);
        textLayout.SetFontSize(fontSize);
        textLayout.SetWrap(wrap);
        textLayout.SetWrapWidth(wrapWidth);
    }

    void SetText(const std::string &str)
    {
        textLayout.SetText(str);
    }

    virtual uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) override;

    virtual vec2 GetDesiredSize() const override;

  private:
    float wrapWidth = 100.0f;

    float fontSize = 0.0f;

    Ref<Font> font;

    vec3 color = vec3(0.0f, 0.0f, 0.0f);

    mutable TextLayout textLayout;
};

}
