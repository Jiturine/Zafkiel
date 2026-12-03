#pragma once
#include "Function/UI/InputEvent.h"
#include "Function/UI/Reply.h"
#include "Function/UI/Theme.h"
#include "Function/UI/Visibility.h"
#include "Function/UI/Clipping.h"

namespace Zafkiel 
{

class DrawElementList;

class TextInputMethodContext;

class WidgetGeometryList;

class Window;

class Widget;

struct WidgetGeometry
{
    vec2 size = vec2(0.0f);

    vec2 position = vec2(0.0f);

    bool Contain(vec2 point) 
    { 
        return point.x >= position.x && point.x <= position.x + size.x
            && point.y >= position.y && point.y <= position.y + size.y;
    }

    vec2 Center()
    {
        return position + size * 0.5f;
    }
};

struct ArrangedWidget
{
    Ref<Widget> widget;

    WidgetGeometry widgetGeometry;
};

struct WidgetPersistentState
{
    WidgetGeometry allocatedGeometry;
    WeakRef<Widget> paintParent;
};

class Widget : public RefCounted
{
  public:
    static void SetCurrentPaintWindow(Window *window) { currentPaintWindow = window; }

    uint32 Draw(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, Ref<Widget> parent, uint32 layerId);

    virtual uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) { return layerId; }

    virtual void ArrangeChildren(WidgetGeometry allocatedGeometry, std::vector<ArrangedWidget> &arrangedChildren) const {}

    virtual Reply OnMouseButtonDown(WidgetGeometry widgetGeometry, PointerEvent &event) { return Reply::Unhandled(); }
    // 从根到命中控件的预览阶段；不替代之后从子到父的冒泡处理。
    virtual Reply OnPreviewMouseButtonDown(WidgetGeometry widgetGeometry, PointerEvent &event) { return Reply::Unhandled(); }

    virtual Reply OnMouseMove(WidgetGeometry widgetGeometry, PointerEvent& event) { return Reply::Unhandled(); }

    virtual Reply OnMouseEnter(WidgetGeometry widgetGeometry, PointerEvent& event) { return Reply::Unhandled(); }

    virtual Reply OnMouseLeave(WidgetGeometry widgetGeometry, PointerEvent& event) { return Reply::Unhandled(); }

    virtual Reply OnMouseButtonUp(WidgetGeometry widgetGeometry, PointerEvent &event) { return Reply::Unhandled(); }

    virtual Reply OnMouseWheel(WidgetGeometry widgetGeometry, PointerEvent &event) { return Reply::Unhandled(); }

    virtual void OnMouseCaptureLost() {}

    virtual Reply OnDragDetected(WidgetGeometry widgetGeometry, PointerEvent &event, vec2 startPosition) { return Reply::Unhandled(); }

    virtual Reply OnDragEnter(WidgetGeometry widgetGeometry, DragDropEvent &event) { return Reply::Unhandled(); }

	virtual Reply OnDragLeave(WidgetGeometry widgetGeometry, DragDropEvent &event) { return Reply::Unhandled(); }

	virtual Reply OnDragOver(WidgetGeometry widgetGeometry, DragDropEvent &event) { return Reply::Unhandled();}

    virtual Reply OnDrop(WidgetGeometry widgetGeometry, DragDropEvent &event) { return Reply::Unhandled(); }

    virtual Reply OnKeyDown(WidgetGeometry widgetGeometry, KeyEvent &event) { return Reply::Unhandled(); }

    virtual Reply OnKeyUp(WidgetGeometry widgetGeometry, KeyEvent &event) { return Reply::Unhandled(); }

    virtual Reply OnTextInput(WidgetGeometry widgetGeometry, TextInputEvent &event) { return Reply::Unhandled(); }

    virtual void OnKeyboardFocusReceived() {}

    virtual void OnKeyboardFocusLost() {}

    virtual TextInputMethodContext *GetTextInputMethodContext() { return nullptr; }

    virtual CursorReply OnCursorQuery(WidgetGeometry widgetGeometry, PointerEvent &event) { return CursorReply::Unhandled(); }
  
    virtual vec2 GetDesiredSize() const = 0;

    bool HasMouseCapture();

    bool HasKeyboardFocus();

    WidgetGeometry GetPaintGeometry() const { return persistentState.allocatedGeometry; }

    Ref<Widget> GetPaintParent() const { return persistentState.paintParent.Lock(); }

    const Visibility &GetVisibility() const { return visibility; }

    void SetVisibility(Visibility inVisibility) { visibility = inVisibility; }

    bool IsEnabled() const { return isEnabled; }

    virtual Widget *SetEnabled(bool enabled)
    {
        isEnabled = enabled;
        return this;
    }

    virtual Widget *SetTheme(Ref<Theme> inTheme)
    {
        theme = MoveTemp(inTheme);
        return this;
    }

    Ref<Theme> GetTheme() const { return theme; }

    // Returns this widget's local theme, the theme currently inherited while
    // laying out/painting it, or the theme resolved during its latest paint.
    Ref<Theme> ResolveTheme() const;

    WidgetClipping GetClipping() const { return clipping; }

    Widget *SetClipping(WidgetClipping inClipping)
    {
        clipping = inClipping;
        return this;
    }

  protected:
    mutable WidgetPersistentState persistentState;

    Visibility visibility = Visibility::Visible;

    WidgetClipping clipping = WidgetClipping::Inherit;

    bool isEnabled = true;

    Ref<Theme> theme;

  private:
    inline static thread_local Window *currentPaintWindow = nullptr;
    inline static thread_local Theme *currentPaintTheme = nullptr;

    Ref<Theme> resolvedTheme;
};

struct WidgetPath
{
    std::vector<ArrangedWidget> widgets;

    void Add(const ArrangedWidget &widget)
    {
        widgets.push_back(widget);
    }

    void Insert(const ArrangedWidget &widget, uint32 index)
    {
        widgets.insert(widgets.begin() + index, widget);
    }

    void Reverse()
    {
        std::reverse(widgets.begin(), widgets.end());
    }

    ArrangedWidget FindArrangedWidget(Ref<Widget> widget) const
    {
        for (auto &arrangedWidget : widgets)
        {
            if (arrangedWidget.widget == widget)
                return arrangedWidget;
        }
        return {};
    }

    bool ContainsWidget(const Ref<Widget> &widget) const
    {
        for (auto &arrangedWidget : widgets)
        {
            if (arrangedWidget.widget == widget)
                return true;
        }
        return false;
    }
};

struct WeakWidgetPath
{
    WeakWidgetPath() = default;

    WeakWidgetPath(const WidgetPath &widgetPath)
    {
        for (auto &arrangedWidget : widgetPath.widgets)
        {
            widgets.push_back(arrangedWidget.widget);
        }
    }

    std::vector<WeakRef<Widget>> widgets;

    WidgetPath ToWidgetPath() const;

    bool ContainsWidget(const Ref<Widget> &widget) const
    {
        for (auto &weakWidget : widgets)
        {
            if (weakWidget.Lock() == widget)
                return true;
        }
        return false;
    }
};

template <typename T, typename... Args>
Ref<T> CreateWidget(Args&&... args)
{
    auto widget = CreateRef<T>();
    widget->Construct(std::forward<Args>(args)...);
    return widget;
}

}
