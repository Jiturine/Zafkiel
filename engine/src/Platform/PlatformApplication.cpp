#include "Platform/PlatformApplication.h"
#include "Platform/Input/Input.h"
#include <SDL3/SDL_events.h>

namespace Zafkiel
{

namespace
{

Ref<PlatformWindow> FindPlatformWindow(
    const std::unordered_map<SDL_WindowID, Ref<PlatformWindow>> &windows,
    SDL_WindowID id)
{
    auto it = windows.find(id);
    return it != windows.end() ? it->second : nullptr;
}

}

PlatformApplication::PlatformApplication()
{
    cursors[CursorType::ResizeUpDown] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
    cursors[CursorType::ResizeLeftRight] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
    cursors[CursorType::ResizeSouthEast] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NWSE_RESIZE);
    cursors[CursorType::ResizeSouthWest] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NESW_RESIZE);
}

PlatformApplication::~PlatformApplication()
{
    for (auto [cursurType, cursor] : cursors)
    {
        SDL_DestroyCursor(cursor);
    }
}

void PlatformApplication::AddPlatformWindow(Ref<PlatformWindow> window)
{
    platformWindows.push_back(window);
    sdlWindowMap[window->GetHandleID()] = window;
}

void PlatformApplication::PollEvents()
{
    SDL_Event sdl_event;
    while (SDL_PollEvent(&sdl_event))
    {
        Input::ProcessEvent(sdl_event);
        switch (sdl_event.type)
        {
        case SDL_EVENT_QUIT:
            shouldQuit = true;
            break;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            if (!platformWindows.empty() && platformWindows.front()->GetHandleID() == sdl_event.window.windowID)
                shouldQuit = true;
            break;
        case SDL_EVENT_WINDOW_MOUSE_ENTER:
        {
            uint32 windowHandle = sdl_event.window.windowID;
            auto window = FindPlatformWindow(sdlWindowMap, windowHandle);
            if (!window) break;

            currentUnderCursorWindow = window;
            break;
        }
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        {
            currentUnderCursorWindow = nullptr;
            break;
        }
        case SDL_EVENT_MOUSE_MOTION:
        {
            uint32 windowHandle = sdl_event.motion.windowID;
            currentUnderCursorWindow = FindPlatformWindow(sdlWindowMap, windowHandle);
            if (!currentUnderCursorWindow) break;
            
            float x = sdl_event.motion.x;
            float y = sdl_event.motion.y;

            currentCursorPosition = vec2(x, y);

            if (eventHandler) eventHandler->OnMouseMove(currentUnderCursorWindow, vec2(x, y));
            break;
        }
        case SDL_EVENT_WINDOW_RESIZED:
        {
            uint32 width = sdl_event.window.data1;
            uint32 height = sdl_event.window.data2;
            uint32 windowHandle = sdl_event.window.windowID;
            auto window = FindPlatformWindow(sdlWindowMap, windowHandle);
            if (!window) break;

            if (eventHandler) eventHandler->OnWindowResize(window, width, height);
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        {
            float x = sdl_event.button.x;
            float y = sdl_event.button.y;
            MouseButton mouseButton = sdl_event.button.button == SDL_BUTTON_LEFT ? MouseButton::Left :
                                      sdl_event.button.button == SDL_BUTTON_RIGHT ? MouseButton::Right :
                                      sdl_event.button.button == SDL_BUTTON_MIDDLE ? MouseButton::Middle : MouseButton::None;

            uint32 windowHandle = sdl_event.window.windowID;
            auto window = FindPlatformWindow(sdlWindowMap, windowHandle);
            if (!window) break;

            if (eventHandler) eventHandler->OnMouseButtonDown(window, vec2(x, y), mouseButton,
                std::max<uint8>(1, sdl_event.button.clicks));
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
            float x = sdl_event.button.x;
            float y = sdl_event.button.y;
            MouseButton mouseButton = sdl_event.button.button == SDL_BUTTON_LEFT ? MouseButton::Left :
                                      sdl_event.button.button == SDL_BUTTON_RIGHT ? MouseButton::Right :
                                      sdl_event.button.button == SDL_BUTTON_MIDDLE ? MouseButton::Middle : MouseButton::None;
            uint32 windowHandle = sdl_event.window.windowID;
            auto window = FindPlatformWindow(sdlWindowMap, windowHandle);
            if (!window) break;

            if (eventHandler) eventHandler->OnMouseButtonUp(window, vec2(x, y), mouseButton);
            break;
        }
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        {
            auto window = FindPlatformWindow(sdlWindowMap, sdl_event.key.windowID);
            if (!window)
                break;

            auto keyCode = static_cast<KeyCode>(sdl_event.key.key);
            auto scanCode = static_cast<Scancode>(sdl_event.key.scancode);
            auto modifiers = static_cast<KeyModifier>(sdl_event.key.mod);

            if (sdl_event.type == SDL_EVENT_KEY_DOWN)
            {
                if (eventHandler) eventHandler->OnKeyDown(window, keyCode, scanCode, modifiers, sdl_event.key.repeat);
            }
            else
            {
                if (eventHandler) eventHandler->OnKeyUp(window, keyCode, scanCode, modifiers, sdl_event.key.repeat);
            }
            break;
        }
        case SDL_EVENT_TEXT_INPUT:
        {
            auto window = FindPlatformWindow(sdlWindowMap, sdl_event.text.windowID);
            if (!window || !sdl_event.text.text)
                break;

            if (eventHandler) eventHandler->OnTextInput(window, std::string(sdl_event.text.text));
            break;
        }
        case SDL_EVENT_TEXT_EDITING:
        {
            auto window = FindPlatformWindow(sdlWindowMap, sdl_event.edit.windowID);
            if (!window || !sdl_event.edit.text)
                break;

            TextCompositionEvent event(
                std::string(sdl_event.edit.text),
                sdl_event.edit.start,
                sdl_event.edit.length);
            if (eventHandler) eventHandler->OnTextComposition(window, event);
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL:
        {
            auto window = FindPlatformWindow(sdlWindowMap, sdl_event.wheel.windowID);
            if (!window)
                break;

            vec2 delta(sdl_event.wheel.x, sdl_event.wheel.y);
            if (sdl_event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
                delta = -delta;

            vec2 position(sdl_event.wheel.mouse_x, sdl_event.wheel.mouse_y);
            currentCursorPosition = position;
            if (eventHandler) eventHandler->OnMouseWheel(window, position, delta);
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
        {
            auto window = FindPlatformWindow(sdlWindowMap, sdl_event.window.windowID);
            if (!window)
                break;

            if (sdl_event.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
            {
                if (eventHandler) eventHandler->OnWindowFocusGained(window);
            }
            else
            {
                if (eventHandler) eventHandler->OnWindowFocusLost(window);
            }
            break;
        }
        }
    }
}

void PlatformApplication::SetCursor(CursorType cursorType)
{
    if (cursorType == CursorType::Default)
        SDL_SetCursor(SDL_GetDefaultCursor());
    else
        SDL_SetCursor(cursors[cursorType]);
}

bool PlatformApplication::StartTextInput(const Ref<PlatformWindow> &window)
{
    return window && SDL_StartTextInput(window->GetHandle());
}

bool PlatformApplication::StopTextInput(const Ref<PlatformWindow> &window)
{
    return window && SDL_StopTextInput(window->GetHandle());
}

bool PlatformApplication::IsTextInputActive(const Ref<PlatformWindow> &window) const
{
    return window && SDL_TextInputActive(window->GetHandle());
}

bool PlatformApplication::ClearTextComposition(const Ref<PlatformWindow> &window)
{
    return window && SDL_ClearComposition(window->GetHandle());
}

bool PlatformApplication::SetTextInputArea(const Ref<PlatformWindow> &window, const TextInputArea &area)
{
    if (!window)
        return false;

    SDL_Rect rect(area.position.x, area.position.y, area.size.x, area.size.y);
    return SDL_SetTextInputArea(window->GetHandle(), &rect, area.cursorOffset);
}

bool PlatformApplication::ClearTextInputArea(const Ref<PlatformWindow> &window)
{
    return window && SDL_SetTextInputArea(window->GetHandle(), nullptr, 0);
}

std::string PlatformApplication::GetClipboardText() const
{
    char *clipboardText = SDL_GetClipboardText();
    if (!clipboardText)
        return {};

    std::string result(clipboardText);
    SDL_free(clipboardText);
    return result;
}

bool PlatformApplication::SetClipboardText(std::string_view text)
{
    std::string nullTerminatedText(text);
    return SDL_SetClipboardText(nullTerminatedText.c_str());
}
  
}
