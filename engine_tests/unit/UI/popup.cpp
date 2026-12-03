#include <catch2/catch_test_macros.hpp>

#include <Function/UI/DrawElementList.h>
#include <Function/UI/PopupLayer.h>
#include <Function/UI/MenuAnchor.h>
#include <Function/UI/UISystem.h>
#include <Function/UI/Window.h>
#include <Function/UI/WidgetGeometryList.h>

using namespace Zafkiel;

namespace
{

class PopupGeometryWidget : public Widget
{
  public:
    explicit PopupGeometryWidget(vec2 desiredSize) : desiredSize(desiredSize) {}

    vec2 GetDesiredSize() const override { return desiredSize; }

    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElements,
                                WidgetGeometryList &geometries, uint32 layerId) override
    {
        geometries.AddWidgetGeometry(this, geometry, drawElements.GetCurrentClipState().rect, layerId);
        return layerId;
    }

  private:
    vec2 desiredSize;
};

class ScopedUISystem
{
  public:
    ScopedUISystem() { UISystem::Init(); }
    ~ScopedUISystem() { UISystem::Destroy(); }
};

class InteractiveWidget : public PopupGeometryWidget
{
  public:
    using PopupGeometryWidget::PopupGeometryWidget;

    Reply OnMouseButtonDown(WidgetGeometry, PointerEvent &) override
    {
        ++mouseDownCount;
        Reply reply = Reply::Handled();
        if (captureOnMouseDown)
            reply.CaptureMouse(this);
        if (focusOnMouseDown)
            reply.SetKeyboardFocus(this);
        return reply;
    }

    void OnMouseCaptureLost() override { ++captureLostCount; }
    void OnKeyboardFocusReceived() override { ++focusReceivedCount; }
    void OnKeyboardFocusLost() override { ++focusLostCount; }

    int mouseDownCount = 0;
    int captureLostCount = 0;
    int focusReceivedCount = 0;
    int focusLostCount = 0;
    bool captureOnMouseDown = false;
    bool focusOnMouseDown = false;
};

class FlatteningWidget : public Widget
{
  public:
    explicit FlatteningWidget(const Ref<Widget> &child) : child(child) {}

    vec2 GetDesiredSize() const override { return child->GetDesiredSize(); }

    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElements,
                                WidgetGeometryList &geometries, uint32 layerId) override
    {
        return child->Draw(
            geometry, drawElements, geometries, persistentState.paintParent.Lock(), layerId + 1);
    }

  private:
    Ref<Widget> child;
};

void DrawWindow(const Ref<Window> &window)
{
    std::vector<DrawElementList> lists;
    window->DrawWindow(lists);
}

}

TEST_CASE("UI popup placement flips and clamps to the window")
{
    const WidgetGeometry window{.size = vec2(100.0f, 80.0f), .position = vec2(0.0f)};

    WidgetGeometry below = PopupLayer::CalculatePopupGeometry(
        window, {.size = vec2(10.0f), .position = vec2(20.0f, 20.0f)},
        vec2(30.0f, 20.0f), PopupPlacement::BelowAnchor);
    REQUIRE(below.position == vec2(20.0f, 30.0f));
    REQUIRE(below.size == vec2(30.0f, 20.0f));

    WidgetGeometry flippedAbove = PopupLayer::CalculatePopupGeometry(
        window, {.size = vec2(10.0f), .position = vec2(20.0f, 70.0f)},
        vec2(30.0f, 30.0f), PopupPlacement::BelowAnchor);
    REQUIRE(flippedAbove.position == vec2(20.0f, 40.0f));

    WidgetGeometry flippedLeft = PopupLayer::CalculatePopupGeometry(
        window, {.size = vec2(10.0f), .position = vec2(90.0f, 20.0f)},
        vec2(30.0f, 20.0f), PopupPlacement::RightOfAnchor);
    REQUIRE(flippedLeft.position == vec2(60.0f, 20.0f));

    WidgetGeometry oversized = PopupLayer::CalculatePopupGeometry(
        window, {.size = vec2(0.0f), .position = vec2(95.0f, 75.0f)},
        vec2(200.0f), PopupPlacement::AtPosition);
    REQUIRE(oversized.position == vec2(0.0f));
    REQUIRE(oversized.size == vec2(100.0f, 80.0f));
}

TEST_CASE("UI hit testing accepts painted widgets with a flattened window parent")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto child = CreateRef<InteractiveWidget>(vec2(40.0f, 20.0f));
    auto flatteningParent = CreateRef<FlatteningWidget>(child);
    window->SetContent(SingleWidgetSlot()[flatteningParent]);
    DrawWindow(window);

    REQUIRE(child->GetPaintParent() == window);
    WidgetPath path = UISystem::Instance().LocateWidgetsInWindow(window, vec2(5.0f));
    REQUIRE(path.ContainsWidget(child));
}

TEST_CASE("UI popup handles are idempotent and opening a root popup replaces its sibling")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<PopupGeometryWidget>(vec2(20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    PopupHandle first = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = CreateRef<PopupGeometryWidget>(vec2(40.0f)),
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    REQUIRE(first.IsValid());
    REQUIRE(first.IsOpen());

    PopupHandle second = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = CreateRef<PopupGeometryWidget>(vec2(40.0f)),
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    REQUIRE_FALSE(first.IsOpen());
    REQUIRE(second.IsOpen());

    second.Dismiss();
    second.Dismiss();
    REQUIRE_FALSE(second.IsOpen());
}

TEST_CASE("UI popup handle becomes harmless after the UI system is destroyed")
{
    PopupHandle popup;
    {
        ScopedUISystem scopedSystem;
        auto window = CreateRef<Window>();
        window->SetSize(200, 120);
        auto owner = CreateRef<PopupGeometryWidget>(vec2(20.0f));
        window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
            .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
            .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
        DrawWindow(window);
        popup = UISystem::Instance().OpenPopup(window, {
            .owner = owner,
            .content = CreateRef<PopupGeometryWidget>(vec2(40.0f)),
            .anchorGeometry = owner->GetPaintGeometry(),
        });
        REQUIRE(popup.IsOpen());
    }

    REQUIRE_FALSE(popup.IsValid());
    REQUIRE_FALSE(popup.IsOpen());
    popup.Dismiss();
}

TEST_CASE("UI closing a parent popup also closes its descendants")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<PopupGeometryWidget>(vec2(20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    auto parentContent = CreateRef<PopupGeometryWidget>(vec2(60.0f, 30.0f));
    PopupHandle parent = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = parentContent,
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    DrawWindow(window);
    PopupHandle child = UISystem::Instance().OpenPopup(window, {
        .owner = parentContent,
        .content = CreateRef<PopupGeometryWidget>(vec2(30.0f)),
        .anchorGeometry = parentContent->GetPaintGeometry(),
        .placement = PopupPlacement::RightOfAnchor,
    });

    REQUIRE(parent.IsOpen());
    REQUIRE(child.IsOpen());
    parent.Dismiss();
    REQUIRE_FALSE(parent.IsOpen());
    REQUIRE_FALSE(child.IsOpen());
}

TEST_CASE("UI popup closes when its owner leaves the active window tree")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<PopupGeometryWidget>(vec2(20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    PopupHandle popup = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = CreateRef<PopupGeometryWidget>(vec2(40.0f)),
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    REQUIRE(popup.IsOpen());

    window->SetContent(SingleWidgetSlot()[CreateRef<PopupGeometryWidget>(vec2(10.0f))]);
    owner = nullptr;
    DrawWindow(window);
    REQUIRE_FALSE(popup.IsOpen());
}

TEST_CASE("UI menu anchor opens factory content using its painted geometry")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto anchor = CreateWidget<MenuAnchor>();
    anchor->SetAnchorContent(SingleWidgetSlot()[CreateRef<PopupGeometryWidget>(vec2(30.0f, 20.0f))]);
    int factoryCalls = 0;
    anchor->SetPopupContentFactory([&factoryCalls]() -> Ref<Widget> {
        ++factoryCalls;
        return CreateRef<PopupGeometryWidget>(vec2(50.0f, 40.0f));
    });
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[anchor]);
    DrawWindow(window);

    REQUIRE(anchor->Open());
    REQUIRE(anchor->IsOpen());
    REQUIRE(factoryCalls == 1);
    REQUIRE(anchor->Open());
    REQUIRE(factoryCalls == 1);
    anchor->Close();
    REQUIRE_FALSE(anchor->IsOpen());
}

TEST_CASE("UI outside popup click dismisses and continues to the underlying widget")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<InteractiveWidget>(vec2(40.0f, 20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    auto popupContent = CreateRef<InteractiveWidget>(vec2(60.0f, 30.0f));
    PopupHandle popup = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = popupContent,
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    DrawWindow(window);

    UISystem::Instance().OnMouseButtonDown(window, vec2(5.0f, 5.0f), MouseButton::Left);
    REQUIRE_FALSE(popup.IsOpen());
    REQUIRE(owner->mouseDownCount == 1);
    REQUIRE(popupContent->mouseDownCount == 0);
}

TEST_CASE("UI click inside popup routes to popup without dismissing it")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<InteractiveWidget>(vec2(40.0f, 20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    auto popupContent = CreateRef<InteractiveWidget>(vec2(60.0f, 30.0f));
    PopupHandle popup = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = popupContent,
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    DrawWindow(window);

    WidgetPath popupPath = UISystem::Instance().LocateWidgetsInWindow(window, vec2(5.0f, 25.0f));
    REQUIRE(popupContent->GetPaintGeometry().position == vec2(0.0f, 20.0f));
    REQUIRE(popupPath.ContainsWidget(popupContent));

    UISystem::Instance().OnMouseButtonDown(window, vec2(5.0f, 25.0f), MouseButton::Left);
    REQUIRE(popup.IsOpen());
    REQUIRE(popupContent->mouseDownCount == 1);
    REQUIRE(owner->mouseDownCount == 0);
}

TEST_CASE("UI escape closes only the top dismissible popup")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<InteractiveWidget>(vec2(40.0f, 20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    auto parentContent = CreateRef<InteractiveWidget>(vec2(60.0f, 30.0f));
    PopupHandle parent = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = parentContent,
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    DrawWindow(window);
    PopupHandle child = UISystem::Instance().OpenPopup(window, {
        .owner = parentContent,
        .content = CreateRef<InteractiveWidget>(vec2(30.0f)),
        .anchorGeometry = parentContent->GetPaintGeometry(),
    });

    UISystem::Instance().OnKeyDown(window, KeyCode::Escape, Scancode::Escape, KeyModifier::None, false);
    REQUIRE(parent.IsOpen());
    REQUIRE_FALSE(child.IsOpen());
}

TEST_CASE("UI escape does not skip a non-dismissible top popup")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<InteractiveWidget>(vec2(40.0f, 20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    PopupHandle popup = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = CreateRef<InteractiveWidget>(vec2(60.0f, 30.0f)),
        .anchorGeometry = owner->GetPaintGeometry(),
        .dismissOnEscape = false,
    });
    UISystem::Instance().OnKeyDown(window, KeyCode::Escape, Scancode::Escape, KeyModifier::None, false);
    REQUIRE(popup.IsOpen());
}

TEST_CASE("UI clicking a parent popup closes only its child popup")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<InteractiveWidget>(vec2(40.0f, 20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    auto parentContent = CreateRef<InteractiveWidget>(vec2(60.0f, 30.0f));
    PopupHandle parent = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = parentContent,
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    DrawWindow(window);
    PopupHandle child = UISystem::Instance().OpenPopup(window, {
        .owner = parentContent,
        .content = CreateRef<InteractiveWidget>(vec2(30.0f)),
        .anchorGeometry = parentContent->GetPaintGeometry(),
        .placement = PopupPlacement::RightOfAnchor,
    });
    DrawWindow(window);

    UISystem::Instance().OnMouseButtonDown(window, vec2(5.0f, 25.0f), MouseButton::Left);
    REQUIRE(parent.IsOpen());
    REQUIRE_FALSE(child.IsOpen());
    REQUIRE(parentContent->mouseDownCount == 1);
}

TEST_CASE("UI popup dismissal releases capture and restores previous keyboard focus")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<InteractiveWidget>(vec2(40.0f, 20.0f));
    owner->focusOnMouseDown = true;
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);
    UISystem::Instance().OnMouseButtonDown(window, vec2(5.0f), MouseButton::Left);
    REQUIRE(owner->HasKeyboardFocus());

    auto popupContent = CreateRef<InteractiveWidget>(vec2(60.0f, 30.0f));
    popupContent->captureOnMouseDown = true;
    PopupHandle popup = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = popupContent,
        .anchorGeometry = owner->GetPaintGeometry(),
        .focusPolicy = PopupFocusPolicy::FocusPopup,
    });
    DrawWindow(window);
    REQUIRE(popupContent->HasKeyboardFocus());
    UISystem::Instance().OnMouseButtonDown(window, vec2(5.0f, 25.0f), MouseButton::Left);
    REQUIRE(popupContent->HasMouseCapture());

    popup.Dismiss();
    REQUIRE(popupContent->captureLostCount == 1);
    REQUIRE(owner->HasKeyboardFocus());
    REQUIRE(popupContent->focusLostCount == 1);
}

TEST_CASE("UI popup layer draws entries above earlier entries with a valid parent path")
{
    auto layer = CreateWidget<PopupLayer>();
    auto firstContent = CreateRef<PopupGeometryWidget>(vec2(30.0f));
    auto secondContent = CreateRef<PopupGeometryWidget>(vec2(30.0f));
    auto firstRoot = CreateWidget<PopupRoot>(firstContent);
    auto secondRoot = CreateWidget<PopupRoot>(secondContent);
    layer->AddEntry({.id = 1, .root = firstRoot, .anchorGeometry = {{10.0f, 10.0f}, {0.0f, 0.0f}}});
    layer->AddEntry({.id = 2, .root = secondRoot, .anchorGeometry = {{10.0f, 10.0f}, {0.0f, 0.0f}}});

    DrawElementList drawElements;
    drawElements.ResetClipping(ClipRect::FromGeometry(vec2(0.0f), vec2(100.0f)));
    WidgetGeometryList geometries;
    layer->Draw({.size = vec2(100.0f), .position = vec2(0.0f)}, drawElements, geometries, nullptr, 4);
    geometries.Sort();

    const auto &elements = geometries.GetElements();
    REQUIRE(elements.size() == 4);
    REQUIRE(elements[0].widget == firstRoot);
    REQUIRE(elements[1].widget == firstContent);
    REQUIRE(elements[2].widget == secondRoot);
    REQUIRE(elements[3].widget == secondContent);
    REQUIRE(elements[1].layerId < elements[3].layerId);
    REQUIRE(firstContent->GetPaintParent() == firstRoot);
    REQUIRE(firstRoot->GetPaintParent() == layer);
}
