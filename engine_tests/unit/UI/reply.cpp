#include <catch2/catch_test_macros.hpp>

#include <Function/UI/Button.h>
#include <Function/UI/Widget.h>

using namespace Zafkiel;

namespace
{

class FocusTestWidget : public Widget
{
  public:
    vec2 GetDesiredSize() const override { return vec2(0.0f); }
};

}

TEST_CASE("UI reply can request and clear keyboard focus")
{
    auto widget = CreateRef<FocusTestWidget>();

    Reply setReply = Reply::Handled().SetKeyboardFocus(widget);
    REQUIRE(setReply.IsHandled());
    REQUIRE(setReply.GetKeyboardFocusReceiver() == widget);
    REQUIRE_FALSE(setReply.NeedClearKeyboardFocus());

    Reply clearReply = Reply::Handled().ClearKeyboardFocus();
    REQUIRE(clearReply.IsHandled());
    REQUIRE_FALSE(clearReply.GetKeyboardFocusReceiver());
    REQUIRE(clearReply.NeedClearKeyboardFocus());
}

TEST_CASE("UI button releases its pressed state when mouse capture is lost")
{
    auto button = CreateWidget<Button>(ButtonClickMethod::DownAndUp);
    PointerEvent mouseDown(vec2(5.0f), MouseButton::Left, {MouseButton::Left});

    REQUIRE(button->OnMouseButtonDown({.size = vec2(20.0f)}, mouseDown).IsHandled());
    REQUIRE(button->IsPressed());

    button->OnMouseCaptureLost();
    REQUIRE_FALSE(button->IsPressed());
}
