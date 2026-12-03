#include "Function/UI/UISystem.h"
#include "Function/UI/Window.h"

namespace Zafkiel
{

UISystem::UISystem()
{
    defaultFont = CreateRef<Font>(FileSystem::ResolveEngineAssetPath("assets/fonts/HarmonyOS_Sans_SC/HarmonyOS_Sans_SC_Regular.ttf"));
}

WidgetPath UISystem::LocateWidgetsInWindow(Ref<Window> window, vec2 screenPosition)
{
    if (!window)
        return {};

    auto &widgetGeometryList = window->GetWidgetGeometryList();

    WidgetPath widgetPath;

    Ref<Widget> curWidget = nullptr;

    for (auto &element : std::views::reverse(widgetGeometryList.GetElements()))
    {
        if (element.widget->GetVisibility().IsHitTestVisible())
        {
            if (!IsWidgetInWindow(element.widget, window))
                continue;

            auto &widgetGeometry = element.widgetGeometry;

            if (widgetGeometry.Contain(screenPosition) && element.clipRect.Contains(screenPosition))
            {
                curWidget = element.widget;
                break;
            }
        }
    }

    while (curWidget)
    {
        widgetPath.Add(ArrangedWidget{curWidget, curWidget->GetPaintGeometry()});
        curWidget = curWidget->GetPaintParent();
    }

    widgetPath.Reverse(); // window -> ... -> 被点击的widget

    // TODO: 考虑移除被禁用的widget

    return widgetPath;
}

void UISystem::OnMouseButtonDown(Ref<PlatformWindow> platformWindow, vec2 position, MouseButton button, uint8 clickCount)
{
    OnMouseButtonDown(FindWindowByPlatformWindow(platformWindow), position, button, clickCount);
}

void UISystem::OnMouseButtonDown(Ref<Window> window, vec2 position, MouseButton button, uint8 clickCount)
{
    pressedMouseButtons.insert(button);

    PointerEvent event(position, button, pressedMouseButtons, clickCount);

    if (!mouseCaptor)
    {
        WidgetPath widgetPath = LocateWidgetsInWindow(window, position);
        if (HandlePopupPointerDown(window, widgetPath))
            widgetPath = LocateWidgetsInWindow(window, position);
        event.SetWidgetPath(&widgetPath);
        for (auto &widget : widgetPath.widgets)
        {
            const Reply reply = widget.widget->OnPreviewMouseButtonDown(widget.widgetGeometry, event);
            ProcessReply(reply, widgetPath, &event);
            if (reply.IsHandled()) return;
        }
        RouteEvent(event, widgetPath, [&event](ArrangedWidget &arrangedWidget) {
            return arrangedWidget.widget->OnMouseButtonDown(arrangedWidget.widgetGeometry, event);
        });
    }
    else
    {
        RouteEvent(event, mouseCaptorPath, [&event](ArrangedWidget &arrangedWidget) {
            return arrangedWidget.widget->OnMouseButtonDown(arrangedWidget.widgetGeometry, event);
        });
    }
}

void UISystem::ClearWidgetInteraction(const Ref<Widget> &widget)
{
    if (IsWidgetInSubtree(mouseCaptor, widget)) SetPointerCaptor(nullptr, {});
    if (IsWidgetInSubtree(keyboardFocusedWidget.Lock(), widget)) ClearKeyboardFocus();
    if (IsWidgetInSubtree(dragDetectionState.dragDetector, widget)) dragDetectionState = {};
    // 最小化时可能暂不重绘，不能让上一帧的命中表继续引用已关闭面板或旧 World 的行。
    for (const auto &window : windows)
        std::erase_if(window->GetWidgetGeometryList().GetElements(), [&](const auto &element) {
            return IsWidgetInSubtree(element.widget, widget);
        });
}

void UISystem::ResetPointerInteraction()
{
    SetPointerCaptor(nullptr, {});
    ClearKeyboardFocus();
    dragDetectionState = {};
    dragDropOperation = nullptr;
    lastWidgetsUnderCursor = {};
    pressedMouseButtons.clear();
}

void UISystem::OnMouseMove(Ref<PlatformWindow> platformWindow, vec2 position)
{
    PointerEvent event(position, MouseButton::None, pressedMouseButtons);
    event.SetDeltaPosition(position - lastCursorPosition);

    if (!dragDropOperation) // 已开始拖拽，则不该检测新的拖拽
    {
        if (DetectDrag(event))
        {
            lastWidgetsUnderCursor = dragDetectionState.dragDetectorPath;
            WidgetPath dragRoutePath = dragDetectionState.dragDetectorPath.ToWidgetPath();
            RouteEvent(event, dragRoutePath, [this, &event](ArrangedWidget &arrangedWidget) {
                return arrangedWidget.widget->OnDragDetected(arrangedWidget.widgetGeometry, event, dragDetectionState.startPosition);
            });
            dragDetectionState.dragDetector = nullptr;
        }
    }

    auto window = FindWindowByPlatformWindow(platformWindow);
    WidgetPath widgetPath = LocateWidgetsInWindow(window, position);
    
    DragDropEvent dragDropEvent(event, dragDropOperation);
    for (auto &widget : lastWidgetsUnderCursor.widgets | std::views::reverse)
    {
        if (widget.IsValid())
        {
            auto actualWidget = widget.Lock();
            if (!widgetPath.ContainsWidget(actualWidget))
            {
                ArrangedWidget arrangedWidget{actualWidget, actualWidget->GetPaintGeometry()};
                if (dragDropOperation)
                {
                    arrangedWidget.widget->OnDragLeave(arrangedWidget.widgetGeometry, dragDropEvent);
                }
                else
                {
                    arrangedWidget.widget->OnMouseLeave(arrangedWidget.widgetGeometry, event);
                }
            }
        }
    }

    if (!mouseCaptor)
    {
        RouteEvent(event, widgetPath, [this, &event](ArrangedWidget &arrangedWidget) {
            if (dragDropOperation)
            {
                if (!lastWidgetsUnderCursor.ContainsWidget(arrangedWidget.widget))
                {
                    DragDropEvent dragDropEvent(event, dragDropOperation);
                    return arrangedWidget.widget->OnDragEnter(arrangedWidget.widgetGeometry, dragDropEvent);
                }
                return Reply::Unhandled();
            }
            else
            {
                if (!lastWidgetsUnderCursor.ContainsWidget(arrangedWidget.widget))
                {
                    return arrangedWidget.widget->OnMouseEnter(arrangedWidget.widgetGeometry, event);
                }
                return Reply::Unhandled();
            }
        });

        RouteEvent(event, widgetPath, [this, &event](ArrangedWidget &arrangedWidget) {
            if (dragDropOperation)
            {
                DragDropEvent dragDropEvent(event, dragDropOperation);
                return arrangedWidget.widget->OnDragOver(arrangedWidget.widgetGeometry, dragDropEvent);
            }
            else
            {
                return arrangedWidget.widget->OnMouseMove(arrangedWidget.widgetGeometry, event);
            }
        });
    }
    else 
    {
        RouteEvent(event, mouseCaptorPath, [this, &event](ArrangedWidget &arrangedWidget) {
            if (!lastWidgetsUnderCursor.ContainsWidget(arrangedWidget.widget))
            {
                return arrangedWidget.widget->OnMouseEnter(arrangedWidget.widgetGeometry, event);
            }
            return Reply::Unhandled();
        });

        RouteEvent(event, mouseCaptorPath, [&event](ArrangedWidget &arrangedWidget) {
            return arrangedWidget.widget->OnMouseMove(arrangedWidget.widgetGeometry, event);
        });
    }

    if (dragDropOperation)
    {
        dragDropOperation->OnDragged(dragDropEvent);
    }

    lastCursorPosition = position;
    lastWidgetsUnderCursor = WeakWidgetPath(widgetPath);
}

void UISystem::OnMouseButtonUp(Ref<PlatformWindow> platformWindow, vec2 position, MouseButton button)
{
    pressedMouseButtons.erase(button);
    PointerEvent event(position, button, pressedMouseButtons);

    if (dragDetectionState.button == button)
    {
        dragDetectionState.dragDetector = nullptr;
        dragDetectionState.dragDetectorPath.widgets.clear();
    }

    auto window = FindWindowByPlatformWindow(platformWindow);
    WidgetPath widgetPath = LocateWidgetsInWindow(window, position);

    if (!mouseCaptor)
    {
        Ref<DragDropOperation> tempDragDropOperation = nullptr;
        if (dragDropOperation)
        {
            tempDragDropOperation = dragDropOperation;
            dragDropOperation = nullptr;
        }
        auto reply = RouteEvent(event, widgetPath, [&tempDragDropOperation, &event](ArrangedWidget &arrangedWidget) {
            if (tempDragDropOperation)
            {
                DragDropEvent dragDropEvent(event, tempDragDropOperation);
                return arrangedWidget.widget->OnDrop(arrangedWidget.widgetGeometry, dragDropEvent);
            }
            else
            {
                return arrangedWidget.widget->OnMouseButtonUp(arrangedWidget.widgetGeometry, event);
            }
        });
        if (tempDragDropOperation)
        {
            DragDropEvent dragDropEvent(event, tempDragDropOperation);
            tempDragDropOperation->OnDrop(reply.IsHandled(), dragDropEvent);
        }
    }
    else
    {
        RouteEvent(event, mouseCaptorPath, [&event](ArrangedWidget &arrangedWidget) {
            return arrangedWidget.widget->OnMouseButtonUp(arrangedWidget.widgetGeometry, event);
        });
    }
}

void UISystem::OnKeyDown(Ref<PlatformWindow> window, KeyCode keyCode, Scancode scanCode, KeyModifier modifiers, bool isRepeat)
{
    OnKeyDown(FindWindowByPlatformWindow(window), keyCode, scanCode, modifiers, isRepeat);
}

void UISystem::OnKeyDown(Ref<Window> window, KeyCode keyCode, Scancode scanCode, KeyModifier modifiers, bool isRepeat)
{
    if (keyCode == KeyCode::Escape && DismissTopPopupOnEscape(window))
        return;

    auto focusedWindow = keyboardFocusedWindow.Lock();
    if (!focusedWindow || focusedWindow != window)
        return;

    KeyEvent event(keyCode, scanCode, modifiers, isRepeat);
    WidgetPath widgetPath = GetKeyboardFocusPath();
    RouteKeyEvent(event, widgetPath, [&event](ArrangedWidget &arrangedWidget) {
        return arrangedWidget.widget->OnKeyDown(arrangedWidget.widgetGeometry, event);
    });
    UpdateTextInputMethodContext();
}

void UISystem::OnKeyUp(Ref<PlatformWindow> window, KeyCode keyCode, Scancode scanCode, KeyModifier modifiers, bool isRepeat)
{
    auto focusedWindow = keyboardFocusedWindow.Lock();
    if (!focusedWindow || focusedWindow->GetNativeWindow()->GetHandle() != window->GetHandle())
        return;

    KeyEvent event(keyCode, scanCode, modifiers, isRepeat);
    WidgetPath widgetPath = GetKeyboardFocusPath();
    RouteKeyEvent(event, widgetPath, [&event](ArrangedWidget &arrangedWidget) {
        return arrangedWidget.widget->OnKeyUp(arrangedWidget.widgetGeometry, event);
    });
    UpdateTextInputMethodContext();
}

void UISystem::OnTextInput(Ref<PlatformWindow> window, const std::string &text)
{
    auto focusedWindow = keyboardFocusedWindow.Lock();
    if (!focusedWindow || focusedWindow->GetNativeWindow()->GetHandle() != window->GetHandle())
        return;

    TextInputEvent event(text);
    WidgetPath widgetPath = GetKeyboardFocusPath();
    RouteTextInputEvent(event, widgetPath, [&event](ArrangedWidget &arrangedWidget) {
        return arrangedWidget.widget->OnTextInput(arrangedWidget.widgetGeometry, event);
    });
    UpdateTextInputMethodContext();
}

void UISystem::OnTextComposition(Ref<PlatformWindow> window, const TextCompositionEvent &event)
{
    auto focusedWindow = keyboardFocusedWindow.Lock();
    if (!focusedWindow || focusedWindow->GetNativeWindow()->GetHandle() != window->GetHandle())
        return;

    if (auto *context = GetActiveTextInputMethodContext())
    {
        context->OnTextComposition(event);
        UpdateTextInputMethodContext();
    }
}

void UISystem::OnMouseWheel(Ref<PlatformWindow> window, vec2 position, vec2 delta)
{
    PointerEvent event(position, MouseButton::None, pressedMouseButtons);
    event.SetDeltaWheel(delta);

    auto uiWindow = FindWindowByPlatformWindow(window);
    WidgetPath widgetPath = LocateWidgetsInWindow(uiWindow, position);
    RouteEvent(event, widgetPath, [&event](ArrangedWidget &arrangedWidget) {
        return arrangedWidget.widget->OnMouseWheel(arrangedWidget.widgetGeometry, event);
    });
}

void UISystem::OnWindowFocusGained(Ref<PlatformWindow> window) {}

void UISystem::OnWindowFocusLost(Ref<PlatformWindow> window)
{
    DismissAllPopups(FindWindowByPlatformWindow(window));

    pressedMouseButtons.clear();

    dragDetectionState.dragDetector = nullptr;
    dragDetectionState.button = MouseButton::None;
    dragDetectionState.dragDetectorPath.widgets.clear();

    SetPointerCaptor(nullptr, {});

    if (dragDropOperation)
    {
        Ref<DragDropOperation> cancelledOperation = dragDropOperation;
        dragDropOperation = nullptr;

        PointerEvent pointerEvent(lastCursorPosition, MouseButton::None, pressedMouseButtons);
        DragDropEvent dragDropEvent(pointerEvent, cancelledOperation);
        cancelledOperation->OnDrop(false, dragDropEvent);
    }

    auto focusedWindow = keyboardFocusedWindow.Lock();
    if (focusedWindow && focusedWindow->GetNativeWindow()->GetHandle() == window->GetHandle())
        ClearKeyboardFocus();
}

void UISystem::SetPointerCaptor(Ref<Widget> captor, const WidgetPath &widgetPath)
{
    if (mouseCaptor == captor)
    {
        if (captor)
            mouseCaptorPath = widgetPath;
        return;
    }

    Ref<Widget> previousCaptor = mouseCaptor;
    mouseCaptor = captor;
    mouseCaptorPath = captor ? widgetPath : WidgetPath{};

    if (previousCaptor)
        previousCaptor->OnMouseCaptureLost();
}

Ref<Window> UISystem::FindWindowByPlatformWindow(Ref<PlatformWindow> platformWindow)
{
    for (auto &window : windows)
    {
        if (window->GetNativeWindow()->GetHandle() == platformWindow->GetHandle())
        {
            return window;
        }
    }
    return nullptr;
}

void UISystem::OnWindowResize(Ref<PlatformWindow> platformWindow, uint32 width, uint32 height)
{
    platformWindow->SetWidth(width);
    platformWindow->SetHeight(height);
    
    auto window = FindWindowByPlatformWindow(platformWindow);
    
    if (window)
    {
        window->OnWindowResize(width, height);
    }
}

Reply UISystem::RouteEvent(PointerEvent &event, WidgetPath &widgetPath, std::function<Reply(ArrangedWidget &)> func)
{
    event.SetWidgetPath(&widgetPath);

    Reply reply = Reply::Unhandled();
    for (auto &widget : std::views::reverse(widgetPath.widgets))
    {
        reply = func(widget);
        ProcessReply(reply, widgetPath, &event);

        if (reply.IsHandled()) break;
    }
    return reply;
}

Reply UISystem::RouteKeyEvent(KeyEvent &event, WidgetPath &widgetPath, std::function<Reply(ArrangedWidget &)> func)
{
    Reply reply = Reply::Unhandled();
    for (auto &widget : std::views::reverse(widgetPath.widgets))
    {
        reply = func(widget);
        ProcessReply(reply, widgetPath);
        if (reply.IsHandled()) break;
    }
    return reply;
}

Reply UISystem::RouteTextInputEvent(TextInputEvent &event, WidgetPath &widgetPath, std::function<Reply(ArrangedWidget &)> func)
{
    Reply reply = Reply::Unhandled();
    for (auto &widget : std::views::reverse(widgetPath.widgets))
    {
        reply = func(widget);
        ProcessReply(reply, widgetPath);
        if (reply.IsHandled()) break;
    }
    return reply;
}

void UISystem::ProcessReply(const Reply &reply, const WidgetPath &routingPath, PointerEvent *pointerEvent)
{
    if (auto focusReceiver = reply.GetKeyboardFocusReceiver())
        SetKeyboardFocus(focusReceiver, routingPath);
    else if (reply.NeedClearKeyboardFocus())
        ClearKeyboardFocus();

    if (auto replyMouseCaptor = reply.GetMouseCaptor())
    {
        SetPointerCaptor(replyMouseCaptor, routingPath);
    }
    else if (reply.NeedReleaseMouseCapture())
    {
        SetPointerCaptor(nullptr, {});
    }

    if (auto replyDragDetector = reply.GetDragDetector())
    {
        if (pointerEvent)
        {
            dragDetectionState.dragDetector = replyDragDetector;
            dragDetectionState.dragDetectorPath = routingPath;
            dragDetectionState.button = reply.GetDragDetectMouseButton();
            dragDetectionState.startPosition = pointerEvent->GetPosition();
        }
    }

    if (auto replyDragDropOperation = reply.GetDragDropOperation())
    {
        if (pointerEvent)
        {
            dragDropOperation = replyDragDropOperation;
            auto lastWidgetsPath = lastWidgetsUnderCursor.ToWidgetPath();

            RouteEvent(*pointerEvent, lastWidgetsPath, [pointerEvent](ArrangedWidget &arrangedWidget) {
                return arrangedWidget.widget->OnMouseLeave(arrangedWidget.widgetGeometry, *pointerEvent);
            });

            DragDropEvent dragDropEvent(*pointerEvent, dragDropOperation);
            WidgetPath dragRoutePath = routingPath;
            RouteEvent(*pointerEvent, dragRoutePath, [&dragDropEvent](ArrangedWidget &arrangedWidget) {
                return arrangedWidget.widget->OnDragEnter(arrangedWidget.widgetGeometry, dragDropEvent);
            });
        }
    }
}

void UISystem::SetKeyboardFocus(const Ref<Widget> &widget, const WidgetPath &routingPath)
{
    if (!widget || !routingPath.ContainsWidget(widget))
        return;

    auto oldFocusedWidget = keyboardFocusedWidget.Lock();
    auto oldFocusedWindow = keyboardFocusedWindow.Lock();
    if (oldFocusedWidget == widget)
        return;

    if (oldFocusedWidget)
    {
        if (oldFocusedWindow && textInputMethodActive)
        {
            PlatformApplication::Instance().ClearTextComposition(oldFocusedWindow->GetNativeWindow());
            PlatformApplication::Instance().ClearTextInputArea(oldFocusedWindow->GetNativeWindow());
            PlatformApplication::Instance().StopTextInput(oldFocusedWindow->GetNativeWindow());
            textInputMethodActive = false;
        }
        oldFocusedWidget->OnKeyboardFocusLost();
    }

    WidgetPath focusPath;
    for (const auto &arrangedWidget : routingPath.widgets)
    {
        focusPath.Add(arrangedWidget);
        if (arrangedWidget.widget == widget)
            break;
    }

    keyboardFocusedWidget = widget;
    keyboardFocusPath = WeakWidgetPath(focusPath);
    keyboardFocusedWindow = {};
    if (!routingPath.widgets.empty() && routingPath.widgets.front().widget.Is<Window>())
        keyboardFocusedWindow = routingPath.widgets.front().widget.As<Window>();

    widget->OnKeyboardFocusReceived();
    auto newFocusedWindow = keyboardFocusedWindow.Lock();
    if (newFocusedWindow && widget->GetTextInputMethodContext())
    {
        textInputMethodActive = PlatformApplication::Instance().StartTextInput(newFocusedWindow->GetNativeWindow());
        UpdateTextInputMethodContext();
    }
}

void UISystem::ClearKeyboardFocus()
{
    auto focusedWidget = keyboardFocusedWidget.Lock();
    auto focusedWindow = keyboardFocusedWindow.Lock();
    if (focusedWindow && textInputMethodActive)
    {
        PlatformApplication::Instance().ClearTextComposition(focusedWindow->GetNativeWindow());
        PlatformApplication::Instance().ClearTextInputArea(focusedWindow->GetNativeWindow());
        PlatformApplication::Instance().StopTextInput(focusedWindow->GetNativeWindow());
        textInputMethodActive = false;
    }
    keyboardFocusedWidget = {};
    keyboardFocusedWindow = {};
    keyboardFocusPath.widgets.clear();
    if (focusedWidget)
        focusedWidget->OnKeyboardFocusLost();
}

void UISystem::UpdateTextInputMethodContext()
{
    auto focusedWindow = keyboardFocusedWindow.Lock();
    auto *context = GetActiveTextInputMethodContext();
    if (focusedWindow && context && textInputMethodActive)
        PlatformApplication::Instance().SetTextInputArea(focusedWindow->GetNativeWindow(), context->GetTextInputArea());
}

TextInputMethodContext *UISystem::GetActiveTextInputMethodContext() const
{
    auto focusedWidget = keyboardFocusedWidget.Lock();
    return focusedWidget ? focusedWidget->GetTextInputMethodContext() : nullptr;
}

UISystem::WindowPopupState *UISystem::FindPopupState(const Ref<Window> &window)
{
    for (auto &state : popupStates)
    {
        if (state.window.Lock() == window)
            return &state;
    }
    return nullptr;
}

const UISystem::WindowPopupState *UISystem::FindPopupState(const Ref<Window> &window) const
{
    for (const auto &state : popupStates)
    {
        if (state.window.Lock() == window)
            return &state;
    }
    return nullptr;
}

bool UISystem::IsWidgetInSubtree(const Ref<Widget> &widget, const Ref<Widget> &root) const
{
    Ref<Widget> current = widget;
    while (current)
    {
        if (current == root)
            return true;
        current = current->GetPaintParent();
    }
    return false;
}

bool UISystem::IsWidgetInWindow(const Ref<Widget> &widget, const Ref<Window> &window) const
{
    if (!widget || !window)
        return false;

    Ref<Widget> current = widget;
    Ref<Widget> childOfWindow;
    while (current)
    {
        Ref<Widget> parent = current->GetPaintParent();
        if (parent == window)
        {
            childOfWindow = current;
            break;
        }
        current = parent;
    }

    if (!childOfWindow)
        return widget == window && window->WasWidgetPainted(widget);
    if (childOfWindow != window->GetPopupLayer())
        return window->WasWidgetPainted(widget);

    Ref<Widget> popupRoot = widget;
    while (popupRoot && popupRoot->GetPaintParent() != window->GetPopupLayer())
        popupRoot = popupRoot->GetPaintParent();
    return popupRoot && window->GetPopupLayer()->ContainsRoot(popupRoot);
}

PopupHandle UISystem::OpenPopup(const Ref<Window> &window, PopupDesc desc)
{
    CleanupExpiredPopupStates();
    if (!window || !desc.owner || !desc.content || !IsWidgetInWindow(desc.owner, window))
        return {};

    CleanupInvalidPopups(window);

    WindowPopupState *state = FindPopupState(window);
    if (!state)
    {
        popupStates.push_back({.window = window});
        state = &popupStates.back();
    }

    size_t insertionIndex = 0;
    for (size_t index = 0; index < state->entries.size(); ++index)
    {
        if (IsWidgetInSubtree(desc.owner, state->entries[index].root))
            insertionIndex = index + 1;
    }
    DismissPopupEntriesFrom(*state, insertionIndex);

    const uint64 id = nextPopupId++;
    auto root = CreateWidget<PopupRoot>(desc.content);
    PopupEntry entry{
        .id = id,
        .owner = desc.owner,
        .root = root,
        .dismissOnClickOutside = desc.dismissOnClickOutside,
        .dismissOnOwnerClick = desc.dismissOnOwnerClick,
        .dismissOnEscape = desc.dismissOnEscape,
        .previousFocusedWidget = keyboardFocusedWidget,
        .previousFocusPath = keyboardFocusPath,
    };
    state->entries.push_back(entry);
    window->GetPopupLayer()->AddEntry({
        .id = id,
        .root = root,
        .anchorGeometry = desc.anchorGeometry,
        .placement = desc.placement,
    });

    if (desc.focusPolicy == PopupFocusPolicy::FocusPopup)
    {
        const WidgetGeometry windowGeometry{vec2(window->GetWidth(), window->GetHeight()), vec2(0.0f)};
        const WidgetGeometry popupGeometry = PopupLayer::CalculatePopupGeometry(
            windowGeometry, desc.anchorGeometry, desc.content->GetDesiredSize(), desc.placement);
        WidgetPath path;
        path.Add({window, windowGeometry});
        path.Add({window->GetPopupLayer(), windowGeometry});
        path.Add({root, popupGeometry});
        path.Add({desc.content, popupGeometry});
        SetKeyboardFocus(desc.content, path);
    }

    return PopupHandle(this, id, popupManagerLifetime);
}

void UISystem::DismissPopup(const PopupHandle &handle)
{
    if (handle.manager != this || handle.id == 0)
        return;

    for (auto &state : popupStates)
    {
        for (size_t index = 0; index < state.entries.size(); ++index)
        {
            if (state.entries[index].id == handle.id)
            {
                DismissPopupEntriesFrom(state, index);
                return;
            }
        }
    }
}

void UISystem::DismissAllPopups(const Ref<Window> &window)
{
    if (WindowPopupState *state = FindPopupState(window))
        DismissPopupEntriesFrom(*state, 0);
}

void UISystem::DismissPopupDescendantsOf(const Ref<Widget> &owner)
{
    Ref<Window> window = FindWindowForWidget(owner);
    WindowPopupState *state = FindPopupState(window);
    if (!state)
        return;

    for (size_t index = state->entries.size(); index-- > 0;)
    {
        if (IsWidgetInSubtree(owner, state->entries[index].root))
        {
            DismissPopupEntriesFrom(*state, index + 1);
            return;
        }
    }
}

bool UISystem::IsPopupOpen(const PopupHandle &handle) const
{
    if (handle.manager != this || handle.id == 0)
        return false;
    for (const auto &state : popupStates)
    {
        for (const auto &entry : state.entries)
        {
            if (entry.id == handle.id)
                return true;
        }
    }
    return false;
}

Ref<Window> UISystem::FindWindowForWidget(const Ref<Widget> &widget) const
{
    Ref<Widget> current = widget;
    while (current && current->GetPaintParent())
        current = current->GetPaintParent();
    if (!current || !current.Is<Window>())
        return nullptr;

    Ref<Window> window = current.As<Window>();
    return IsWidgetInWindow(widget, window) ? window : nullptr;
}

void UISystem::PrepareWindowForDraw(const Ref<Window> &window)
{
    CleanupExpiredPopupStates();
    CleanupInvalidPopups(window);
}

void UISystem::CleanupExpiredPopupStates()
{
    std::erase_if(popupStates, [](WindowPopupState &state) {
        if (state.window.IsValid())
            return false;
        state.entries.clear();
        return true;
    });
}

void UISystem::CleanupInvalidPopups(const Ref<Window> &window)
{
    WindowPopupState *state = FindPopupState(window);
    if (!state)
        return;

    for (size_t index = 0; index < state->entries.size(); ++index)
    {
        Ref<Widget> owner = state->entries[index].owner.Lock();
        if (!owner || !IsWidgetInWindow(owner, window))
        {
            DismissPopupEntriesFrom(*state, index);
            return;
        }
    }
}

void UISystem::DismissPopupEntriesFrom(WindowPopupState &state, size_t index, bool restoreFocus)
{
    if (index >= state.entries.size())
        return;

    Ref<Window> window = state.window.Lock();
    if (!window)
    {
        state.entries.erase(state.entries.begin() + index, state.entries.end());
        return;
    }

    const PopupEntry restoreEntry = state.entries[index];
    bool focusWasRemoved = false;
    bool captureWasRemoved = false;
    Ref<Widget> focusedWidget = keyboardFocusedWidget.Lock();
    for (size_t removedIndex = index; removedIndex < state.entries.size(); ++removedIndex)
    {
        focusWasRemoved |= focusedWidget && IsWidgetInSubtree(focusedWidget, state.entries[removedIndex].root);
        captureWasRemoved |= mouseCaptor && IsWidgetInSubtree(mouseCaptor, state.entries[removedIndex].root);
    }

    if (captureWasRemoved)
        SetPointerCaptor(nullptr, {});

    if (focusWasRemoved)
        ClearKeyboardFocus();

    state.entries.erase(state.entries.begin() + index, state.entries.end());
    window->GetPopupLayer()->RemoveEntriesFrom(index);

    if (focusWasRemoved && restoreFocus)
    {
        Ref<Widget> previousFocus = restoreEntry.previousFocusedWidget.Lock();
        WidgetPath previousPath = restoreEntry.previousFocusPath.ToWidgetPath();
        if (previousFocus && IsWidgetInWindow(previousFocus, window) && !previousPath.widgets.empty() &&
            previousPath.widgets.back().widget == previousFocus &&
            previousPath.widgets.front().widget == window)
        {
            SetKeyboardFocus(previousFocus, previousPath);
        }
    }
}

bool UISystem::HandlePopupPointerDown(const Ref<Window> &window, const WidgetPath &path)
{
    CleanupInvalidPopups(window);
    WindowPopupState *state = FindPopupState(window);
    if (!state || state->entries.empty())
        return false;

    for (size_t index = state->entries.size(); index-- > 0;)
    {
        Ref<Widget> owner = state->entries[index].owner.Lock();
        if (owner && path.ContainsWidget(owner) && !state->entries[index].dismissOnOwnerClick)
        {
            if (index + 1 < state->entries.size())
            {
                DismissPopupEntriesFrom(*state, index + 1);
                return true;
            }
            return false;
        }
    }

    for (size_t index = state->entries.size(); index-- > 0;)
    {
        if (path.ContainsWidget(state->entries[index].root))
        {
            if (index + 1 < state->entries.size())
            {
                DismissPopupEntriesFrom(*state, index + 1);
                return true;
            }
            return false;
        }
    }

    size_t dismissFrom = state->entries.size();
    while (dismissFrom > 0 && state->entries[dismissFrom - 1].dismissOnClickOutside)
        --dismissFrom;
    if (dismissFrom < state->entries.size())
    {
        DismissPopupEntriesFrom(*state, dismissFrom);
        return true;
    }
    return false;
}

bool UISystem::DismissTopPopupOnEscape(const Ref<Window> &window)
{
    CleanupInvalidPopups(window);
    WindowPopupState *state = FindPopupState(window);
    if (!state)
        return false;

    if (state->entries.empty() || !state->entries.back().dismissOnEscape)
        return false;

    DismissPopupEntriesFrom(*state, state->entries.size() - 1);
    return true;
}

WidgetPath UISystem::GetKeyboardFocusPath()
{
    WidgetPath path = keyboardFocusPath.ToWidgetPath();
    auto focusedWidget = keyboardFocusedWidget.Lock();
    if (!focusedWidget || path.widgets.empty() || path.widgets.back().widget != focusedWidget)
    {
        ClearKeyboardFocus();
        return {};
    }
    return path;
}

void UISystem::QueryCursor()
{
    if (textInputMethodActive && !keyboardFocusedWidget.IsValid())
        ClearKeyboardFocus();

    WidgetPath queryPath;
    if (mouseCaptor)
    {
        queryPath = mouseCaptorPath;   
    }
    else
    {
        auto platformWindowUnderCursor = PlatformApplication::Instance().GetCurrentUnderCursorWindow();
        if (platformWindowUnderCursor) 
        {
            auto window = FindWindowByPlatformWindow(platformWindowUnderCursor);
            queryPath = LocateWidgetsInWindow(window, PlatformApplication::Instance().GetCurrentCursorPosition());;
        }
        else
        {
            for (auto window : std::views::reverse(windows))
            {
                queryPath = LocateWidgetsInWindow(window, PlatformApplication::Instance().GetCurrentCursorPosition());;
                if (!queryPath.widgets.empty()) break;
            }
        }
    }
    CursorReply cursorReply = CursorReply::Unhandled();
    PointerEvent event(PlatformApplication::Instance().GetCurrentCursorPosition(), MouseButton::None, pressedMouseButtons);
    event.SetWidgetPath(&queryPath);
    for (auto &widget : std::views::reverse(queryPath.widgets))
    {
        cursorReply = widget.widget->OnCursorQuery(widget.widgetGeometry, event);
        if (cursorReply.IsHandled()) break;
    }
    ProcessCursorReply(cursorReply);
}

void UISystem::ProcessCursorReply(const CursorReply &cursorReply)
{
    if (cursorReply.IsHandled())
    {
        PlatformApplication::Instance().SetCursor(cursorReply.GetCursorType());
    }
    else
    {
        PlatformApplication::Instance().SetCursor(CursorType::Default);
    }
}

bool UISystem::DetectDrag(const PointerEvent &pointerEvent)
{
    if (dragDetectionState.dragDetector)
    {
		vec2 dragDelta = dragDetectionState.startPosition - pointerEvent.GetPosition();
		if (dragDelta.x * dragDelta.x + dragDelta.y * dragDelta.y > dragTriggerDistance * dragTriggerDistance)
		{
            return true;
		}
    }
    return false;
}

}
