#pragma once
#include "Function/Render/Font.h"
#include "Function/UI/Widget.h"
#include "Platform/PlatformApplication.h"
#include "Function/UI/Window.h"
#include "Function/UI/TextInputMethodContext.h"
#include "Function/UI/Popup.h"

namespace Zafkiel
{

class UISystem : public Singleton<UISystem, true>, public PlatformApplicationEventHandler
{
  public:
    UISystem();

    void AddWindow(Ref<Window> window) { windows.push_back(window); }

    void ProcessReply(const Reply &reply, const WidgetPath &routingPath, PointerEvent *pointerEvent = nullptr);

    void ProcessCursorReply(const CursorReply &cursorReply);

    void QueryCursor();

    bool DetectDrag(const PointerEvent &pointerEvent);

    bool WidgetHasMouseCapture(Ref<Widget> widget) const { return widget == mouseCaptor; }

    bool WidgetHasKeyboardFocus(Ref<Widget> widget) const { return keyboardFocusedWidget.Lock() == widget; }

    Ref<Widget> GetKeyboardFocusedWidget() const { return keyboardFocusedWidget.Lock(); }

    void ClearKeyboardFocus();

    void UpdateTextInputMethodContext();

    WidgetPath LocateWidgetsInWindow(Ref<Window> window, vec2 screenPosition);

    virtual void OnWindowResize(Ref<PlatformWindow> window, uint32 width, uint32 height) override;
    
    virtual void OnMouseMove(Ref<PlatformWindow> window, vec2 position) override;
  
    virtual void OnMouseButtonDown(Ref<PlatformWindow> window, vec2 position, MouseButton button, uint8 clickCount = 1) override;

    void OnMouseButtonDown(Ref<Window> window, vec2 position, MouseButton button, uint8 clickCount = 1);

    void ClearWidgetInteraction(const Ref<Widget> &widget);
    void ResetPointerInteraction();

    virtual void OnMouseButtonUp(Ref<PlatformWindow> window, vec2 position, MouseButton button) override;

    virtual void OnKeyDown(Ref<PlatformWindow> window, KeyCode keyCode, Scancode scanCode, KeyModifier modifiers, bool isRepeat) override;

    void OnKeyDown(Ref<Window> window, KeyCode keyCode, Scancode scanCode, KeyModifier modifiers, bool isRepeat);

    virtual void OnKeyUp(Ref<PlatformWindow> window, KeyCode keyCode, Scancode scanCode, KeyModifier modifiers, bool isRepeat) override;

    virtual void OnTextInput(Ref<PlatformWindow> window, const std::string &text) override;

    virtual void OnTextComposition(Ref<PlatformWindow> window, const TextCompositionEvent &event) override;

    virtual void OnMouseWheel(Ref<PlatformWindow> window, vec2 position, vec2 delta) override;

    virtual void OnWindowFocusGained(Ref<PlatformWindow> window) override;

    virtual void OnWindowFocusLost(Ref<PlatformWindow> window) override;

    void SetPlatformApplication(PlatformApplication *application)
    {
        platformApplication = application;
    }

    void SetPointerCaptor(Ref<Widget> captor, const WidgetPath &widgetPath);

    Ref<Window> FindWindowByPlatformWindow(Ref<PlatformWindow> platformWindow);

    Ref<Font> GetDefaultFont() const { return defaultFont; }

    PopupHandle OpenPopup(const Ref<Window> &window, PopupDesc desc);

    void DismissPopup(const PopupHandle &handle);

    void DismissAllPopups(const Ref<Window> &window);

    void DismissPopupDescendantsOf(const Ref<Widget> &owner);

    bool IsPopupOpen(const PopupHandle &handle) const;

    void PrepareWindowForDraw(const Ref<Window> &window);

    Ref<Window> FindWindowForWidget(const Ref<Widget> &widget) const;

  private:
    Reply RouteEvent(PointerEvent &event, WidgetPath &widgetPath, std::function<Reply(ArrangedWidget &)> func);

    Reply RouteKeyEvent(KeyEvent &event, WidgetPath &widgetPath, std::function<Reply(ArrangedWidget &)> func);

    Reply RouteTextInputEvent(TextInputEvent &event, WidgetPath &widgetPath, std::function<Reply(ArrangedWidget &)> func);

    void SetKeyboardFocus(const Ref<Widget> &widget, const WidgetPath &routingPath);

    WidgetPath GetKeyboardFocusPath();

    TextInputMethodContext *GetActiveTextInputMethodContext() const;

    struct PopupEntry
    {
        uint64 id = 0;
        WeakRef<Widget> owner;
        Ref<PopupRoot> root;
        bool dismissOnClickOutside = true;
        bool dismissOnOwnerClick = true;
        bool dismissOnEscape = true;
        WeakRef<Widget> previousFocusedWidget;
        WeakWidgetPath previousFocusPath;
    };

    struct WindowPopupState
    {
        WeakRef<Window> window;
        std::vector<PopupEntry> entries;
    };

    WindowPopupState *FindPopupState(const Ref<Window> &window);
    const WindowPopupState *FindPopupState(const Ref<Window> &window) const;
    bool IsWidgetInSubtree(const Ref<Widget> &widget, const Ref<Widget> &root) const;
    bool IsWidgetInWindow(const Ref<Widget> &widget, const Ref<Window> &window) const;
    void CleanupInvalidPopups(const Ref<Window> &window);
    void DismissPopupEntriesFrom(WindowPopupState &state, size_t index, bool restoreFocus = true);
    bool HandlePopupPointerDown(const Ref<Window> &window, const WidgetPath &path);
    bool DismissTopPopupOnEscape(const Ref<Window> &window);
    void CleanupExpiredPopupStates();

    static constexpr float dragTriggerDistance = 10.0f;

    Ref<Widget> mouseCaptor;

    WidgetPath mouseCaptorPath;

    WeakRef<Widget> keyboardFocusedWidget;

    WeakRef<Window> keyboardFocusedWindow;

    WeakWidgetPath keyboardFocusPath;

    struct DragDetectionState
    {
        Ref<Widget> dragDetector;
        MouseButton button = MouseButton::None;
        vec2 startPosition;
        WeakWidgetPath dragDetectorPath;
    } dragDetectionState;

    Ref<DragDropOperation> dragDropOperation;

    vec2 lastCursorPosition;

    WeakWidgetPath lastWidgetsUnderCursor;

    std::set<MouseButton> pressedMouseButtons;

    std::vector<Ref<Window>> windows;

    PlatformApplication *platformApplication;

    Ref<Font> defaultFont;

    bool textInputMethodActive = false;

    uint64 nextPopupId = 1;

    std::vector<WindowPopupState> popupStates;

    std::shared_ptr<void> popupManagerLifetime = std::make_shared<uint8>(0);
};


}
