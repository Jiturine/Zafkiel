#include "Function/UI/Button.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/UISystem.h"
#include "Function/UI/WidgetGeometryList.h"

namespace Zafkiel
{

uint32 Button::GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId)
{
    widgetGeometryList.AddWidgetGeometry(this, allocatedGeometry, drawElementList.GetCurrentClipState().rect, layerId);
    return CompoundWidget::GenerateDrawElements(allocatedGeometry, drawElementList, widgetGeometryList, layerId);
}

Reply Button::OnMouseButtonDown(WidgetGeometry widgetGeometry, PointerEvent &event)
{
    Reply reply = Reply::Unhandled();

    if (isEnabled && event.GetEffectingButton() == MouseButton::Left)
    {
        Press();

        if (clickMethod == ButtonClickMethod::MouseDown)
        {
            reply = ExecuteOnClick();
            assert(reply.IsHandled());
        }
        else if (clickMethod == ButtonClickMethod::PreciseClick)
        {
            reply = Reply::Handled();
        }
        else
        {
            reply = Reply::Handled().CaptureMouse(this);

            if (allowDragDrop)
            {
                reply.DetectDrag(this, MouseButton::Left);
            }
        }
    }
    return reply;
}

Reply Button::OnMouseButtonUp(WidgetGeometry widgetGeometry, PointerEvent &event)
{
    Reply reply = Reply::Unhandled();

    bool mustBePressed = (clickMethod == ButtonClickMethod::DownAndUp || clickMethod == ButtonClickMethod::PreciseClick);
    bool shouldTriggerRelease = (!mustBePressed || (mustBePressed && isPressed));

    if (shouldTriggerRelease)
    {
        Release();

        if (isEnabled && clickMethod != ButtonClickMethod::MouseDown)
        {
            if (widgetGeometry.Contain(event.GetPosition()))
            {
                if (clickMethod == ButtonClickMethod::MouseUp || (clickMethod == ButtonClickMethod::DownAndUp && HasMouseCapture()))
                {
                    reply = ExecuteOnClick();
                }
            }
        }

        if (!reply.IsHandled())
        {
            reply = Reply::Handled();
        }
    }

    if (reply.GetMouseCaptor() == nullptr && HasMouseCapture())
    {
        reply.ReleaseMouseCapture();
    }

    return reply;
}

void Button::OnMouseCaptureLost()
{
    Release();
}

Reply Button::ExecuteOnClick()
{
    // TODO: 播放可配置的音效

    if (onClicked.IsBound())
    {
        auto reply = onClicked.Execute();
        return reply;
    }
    else
    {
        return Reply::Handled();
    }
}

void Button::Press()
{
    if (!isPressed)
    {
        isPressed = true;
        if (onPressed.IsBound())
            onPressed.Execute();
        // 播放音效

    }
}

void Button::Release()
{
    if (isPressed)
    {
        isPressed = false;
        if (onReleased.IsBound())
            onReleased.Execute();
        // 播放音效
    }
}

}
