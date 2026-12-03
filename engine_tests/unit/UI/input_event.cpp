#include <catch2/catch_test_macros.hpp>

#include <Function/UI/InputEvent.h>
#include <Platform/Input/TextInput.h>

using namespace Zafkiel;

TEST_CASE("UI text input event preserves the complete UTF-8 submission")
{
    const std::string submittedText = "Hello, 你好 😀";
    TextInputEvent event(submittedText);

    REQUIRE(event.GetText() == submittedText);
}

TEST_CASE("UI key event preserves physical key and modifier state")
{
    KeyEvent event(
        KeyCode::S,
        Scancode::S,
        KeyModifier::LeftCtrl | KeyModifier::RightShift,
        true);

    REQUIRE(event.GetKeyCode() == KeyCode::S);
    REQUIRE(event.GetScanCode() == Scancode::S);
    REQUIRE(event.IsControlDown());
    REQUIRE(event.IsShiftDown());
    REQUIRE_FALSE(event.IsAltDown());
    REQUIRE(event.IsRepeat());
}

TEST_CASE("UI pointer event preserves two-dimensional wheel delta")
{
    PointerEvent event(vec2(12.0f, 24.0f), MouseButton::None, {});
    event.SetDeltaWheel(vec2(-2.5f, 3.0f));

    REQUIRE(event.GetDeltaWheel() == vec2(-2.5f, 3.0f));
}

TEST_CASE("UI pointer event preserves platform double click count")
{
    PointerEvent single(vec2(12, 24), MouseButton::Left, {MouseButton::Left});
    PointerEvent twice(vec2(12, 24), MouseButton::Left, {MouseButton::Left}, 2);
    REQUIRE(single.GetClickCount() == 1);
    REQUIRE(twice.GetClickCount() == 2);
    DragDropEvent copy(twice, nullptr);
    REQUIRE(copy.GetClickCount() == 2);
}

TEST_CASE("Text composition event preserves UTF-8 preedit and character selection")
{
    TextCompositionEvent event("nihao 你好", 2, 3);

    REQUIRE(event.GetText() == "nihao 你好");
    REQUIRE(event.GetSelectionStart() == 2);
    REQUIRE(event.GetSelectionLength() == 3);
}

TEST_CASE("Text input area preserves platform pixel geometry and caret offset")
{
    TextInputArea area{
        .position = ivec2(10, 20),
        .size = ivec2(200, 30),
        .cursorOffset = 48,
    };

    REQUIRE(area.position == ivec2(10, 20));
    REQUIRE(area.size == ivec2(200, 30));
    REQUIRE(area.cursorOffset == 48);
}
