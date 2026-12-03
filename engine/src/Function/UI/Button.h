#pragma once

#include "Function/UI/CompoundWidget.h"

namespace Zafkiel
{

enum class ButtonClickMethod
{
    DownAndUp,
    MouseDown,
    MouseUp,
    PreciseClick
};

class Button : public CompoundWidget
{
  public:
    void Construct(ButtonClickMethod clickMethod)
    {
        this->clickMethod = clickMethod;
    }

    virtual uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) override;

    virtual Reply OnMouseButtonDown(WidgetGeometry widgetGeometry, PointerEvent &event) override;

    virtual Reply OnMouseButtonUp(WidgetGeometry widgetGeometry, PointerEvent &event) override;

    virtual void OnMouseCaptureLost() override;

    void SetOnClicked(Delegate<Reply()> onClicked)
    {
        this->onClicked = onClicked;
    }

    void Press();

    void Release();

    bool IsPressed() const { return isPressed; }

    Button *SetEnabled(bool enabled) override
    {
        if (!enabled)
            Release();
        Widget::SetEnabled(enabled);
        return this;
    }

  protected:
    virtual Reply ExecuteOnClick();

  private:

    Delegate<Reply()> onClicked;

    Delegate<void()> onPressed;

    Delegate<void()> onReleased;

    ButtonClickMethod clickMethod;

    bool isPressed = false;

    bool allowDragDrop = false;
};

}
