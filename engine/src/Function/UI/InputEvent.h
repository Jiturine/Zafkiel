#pragma once
#include "Platform/Input/Keycode.h"

namespace Zafkiel
{
class Widget;

class InputEvent
{
  public:


};

class WidgetPath;

class PointerEvent : public InputEvent
{
  public:
    PointerEvent(vec2 position, MouseButton effectingButton, const std::set<MouseButton> &pressedButtons, uint8 clickCount = 1)
        : position(position), effectingButton(effectingButton), pressedButtons(pressedButtons), clickCount(clickCount) {}

    void SetWidgetPath(const WidgetPath *path) { widgetPath = path; }

    void SetDeltaPosition(vec2 delta) { deltaPosition = delta; }

    void SetDeltaWheel(vec2 delta) { deltaWheel = delta; }

    vec2 GetPosition() const { return position; }

    MouseButton GetEffectingButton() const { return effectingButton; }
    uint8 GetClickCount() const { return clickCount; }

    const std::set<MouseButton> &GetPressedButtons() const { return pressedButtons; }

    bool IsMouseButtonPressed(MouseButton button) const { return pressedButtons.contains(button); }

    vec2 GetDeltaPosition() const { return deltaPosition; }

    vec2 GetDeltaWheel() const { return deltaWheel; }

    const WidgetPath *GetWidgetPath() const { return widgetPath; }

  private:
    vec2 position;

    MouseButton effectingButton;

    std::set<MouseButton> pressedButtons;

    vec2 deltaPosition = vec2(0.0f);

    vec2 deltaWheel = vec2(0.0f);

    const WidgetPath *widgetPath = nullptr;
    uint8 clickCount = 1;
};

class DragDropEvent;

class DragDropOperation : public RefCounted
{
  public:
    virtual Ref<Widget> GetDecorator() const;

    virtual void OnDragged(const DragDropEvent &dragDropEvent) {}

    virtual void OnDrop(bool handled, const DragDropEvent &dragDropEvent) {}
};

class DragDropEvent : public PointerEvent
{
  public:
    DragDropEvent(PointerEvent &event, const Ref<DragDropOperation> &dragDropOperation)
        : PointerEvent(event), operation(dragDropOperation) {}

    Ref<DragDropOperation> GetOperation() const { return operation; }

  private:
    Ref<DragDropOperation> operation;
};

class KeyEvent : public InputEvent
{
  public:
    KeyEvent(KeyCode keyCode, Scancode scanCode, KeyModifier modifiers, bool repeat)
        : keyCode(keyCode), scanCode(scanCode), modifiers(modifiers), repeat(repeat) {}

    KeyCode GetKeyCode() const { return keyCode; }

    Scancode GetScanCode() const { return scanCode; }

    KeyModifier GetModifiers() const { return modifiers; }

    bool IsRepeat() const { return repeat; }

    bool IsControlDown() const { return HasAnyModifier(modifiers, KeyModifier::Ctrl); }

    bool IsShiftDown() const { return HasAnyModifier(modifiers, KeyModifier::Shift); }

    bool IsAltDown() const { return HasAnyModifier(modifiers, KeyModifier::Alt); }

    bool IsGuiDown() const { return HasAnyModifier(modifiers, KeyModifier::Gui); }

  private:
    KeyCode keyCode;

    Scancode scanCode;

    KeyModifier modifiers;

    bool repeat;
};

class TextInputEvent : public InputEvent
{
  public:
    explicit TextInputEvent(std::string text)
        : text(MoveTemp(text)) {}

    const std::string &GetText() const { return text; }

  private:
    std::string text;
};

}
