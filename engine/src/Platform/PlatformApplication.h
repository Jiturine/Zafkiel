#pragma once
#include "Platform/Input/Keycode.h"
#include "Platform/Input/TextInput.h"
#include "Platform/Cursor.h"
#include "Platform/PlatformWindow/PlatformWindow.h"
#include <SDL3/SDL.h>

namespace Zafkiel
{

class PlatformApplicationEventHandler
{
  public:
    virtual void OnWindowResize(Ref<PlatformWindow> window, uint32 width, uint32 height) {}
  
    virtual void OnMouseButtonDown(Ref<PlatformWindow> window, vec2 position, MouseButton button, uint8 clickCount = 1) {}

    virtual void OnMouseButtonUp(Ref<PlatformWindow> window, vec2 position, MouseButton button) {}

    virtual void OnMouseMove(Ref<PlatformWindow> window, vec2 position) {}

    virtual void OnKeyDown(Ref<PlatformWindow> window, KeyCode keyCode, Scancode scanCode, KeyModifier modifiers, bool isRepeat) {}

    virtual void OnKeyUp(Ref<PlatformWindow> window, KeyCode keyCode, Scancode scanCode, KeyModifier modifiers, bool isRepeat) {}

    virtual void OnTextInput(Ref<PlatformWindow> window, const std::string &text) {}

    virtual void OnTextComposition(Ref<PlatformWindow> window, const TextCompositionEvent &event) {}

    virtual void OnMouseWheel(Ref<PlatformWindow> window, vec2 position, vec2 delta) {}

    virtual void OnWindowFocusGained(Ref<PlatformWindow> window) {}

    virtual void OnWindowFocusLost(Ref<PlatformWindow> window) {}
};

class PlatformApplication : public Singleton<PlatformApplication, true>
{
  public:
    PlatformApplication();

    ~PlatformApplication();

    void AddPlatformWindow(Ref<PlatformWindow> window);

    void PollEvents();

    void SetEventHandler(PlatformApplicationEventHandler *handler) { eventHandler = handler; }

    void SetCursor(CursorType cursorType);

    bool StartTextInput(const Ref<PlatformWindow> &window);

    bool StopTextInput(const Ref<PlatformWindow> &window);

    bool IsTextInputActive(const Ref<PlatformWindow> &window) const;

    bool ClearTextComposition(const Ref<PlatformWindow> &window);

    bool SetTextInputArea(const Ref<PlatformWindow> &window, const TextInputArea &area);

    bool ClearTextInputArea(const Ref<PlatformWindow> &window);

    std::string GetClipboardText() const;

    bool SetClipboardText(std::string_view text);

    bool ShouldQuit() const { return shouldQuit; }
    void CancelQuit() { shouldQuit = false; }

    Ref<PlatformWindow> GetCurrentUnderCursorWindow() { return currentUnderCursorWindow; }

    vec2 GetCurrentCursorPosition() { return currentCursorPosition; }

  private:
    PlatformApplicationEventHandler *eventHandler = nullptr;

    std::unordered_map<SDL_WindowID, Ref<PlatformWindow>> sdlWindowMap;

    Ref<PlatformWindow> currentUnderCursorWindow;

    vec2 currentCursorPosition = vec2(0.0f);

    std::vector<Ref<PlatformWindow>> platformWindows;

    std::unordered_map<CursorType, SDL_Cursor *> cursors;

    bool shouldQuit = false;
};

}
