#include <catch2/catch_test_macros.hpp>

#include <Function/UI/EditableText.h>
#include <Function/UI/EditableTextBox.h>
#include <Function/UI/SearchBox.h>

using namespace Zafkiel;

namespace
{

KeyEvent Key(KeyCode keyCode, KeyModifier modifiers = KeyModifier::None)
{
    return KeyEvent(keyCode, Scancode::Unknown, modifiers, false);
}


}

TEST_CASE("UI editable text edits at grapheme boundaries")
{
    EditableText editable;
    editable.Construct("a你😀b", nullptr, 12.0f, vec3(1.0f));

    auto left = Key(KeyCode::Left);
    REQUIRE(editable.OnKeyDown({}, left).IsHandled());
    REQUIRE(editable.GetCaretOffset() == std::string("a你😀").size());

    auto backspace = Key(KeyCode::Backspace);
    REQUIRE(editable.OnKeyDown({}, backspace).IsHandled());
    REQUIRE(editable.GetText() == "a你b");
    REQUIRE(editable.GetCaretOffset() == std::string("a你").size());
}

TEST_CASE("UI editable text replaces selection with committed UTF-8 input")
{
    EditableText editable;
    editable.Construct("hello", nullptr, 12.0f, vec3(1.0f));

    auto selectAll = Key(KeyCode::A, KeyModifier::LeftCtrl);
    REQUIRE(editable.OnKeyDown({}, selectAll).IsHandled());
    REQUIRE(editable.GetSelection() == TextRange{0, 5});

    TextInputEvent input("你好😀");
    REQUIRE(editable.OnTextInput({}, input).IsHandled());
    REQUIRE(editable.GetText() == "你好😀");
    REQUIRE(editable.GetCaretOffset() == std::string("你好😀").size());
    REQUIRE(editable.GetSelection().beginByte == editable.GetSelection().endByte);
}

TEST_CASE("UI editable text keeps IME composition separate from committed text")
{
    EditableText editable;
    editable.Construct("ab", nullptr, 12.0f, vec3(1.0f));

    editable.OnTextComposition(TextCompositionEvent("ni", 1, 0));
    REQUIRE(editable.GetCompositionText() == "ni");
    REQUIRE(editable.GetText() == "ab");

    TextInputEvent input("你");
    editable.OnTextInput({}, input);
    REQUIRE(editable.GetCompositionText().empty());
    REQUIRE(editable.GetText() == "ab你");
}

TEST_CASE("UI editable text shift navigation extends grapheme-safe selection")
{
    EditableText editable;
    editable.Construct("a😀b", nullptr, 12.0f, vec3(1.0f));

    auto shiftLeft = Key(KeyCode::Left, KeyModifier::LeftShift);
    editable.OnKeyDown({}, shiftLeft);
    editable.OnKeyDown({}, shiftLeft);

    const auto selection = editable.GetSelection();
    REQUIRE(std::string_view(editable.GetText()).substr(selection.beginByte, selection.endByte - selection.beginByte) == "😀b");
}

TEST_CASE("UI editable text distinguishes live changes from commits")
{
    EditableText editable;
    editable.Construct("", nullptr, 12.0f, vec3(1.0f));
    std::vector<std::string> changes;
    std::vector<EditableText::CommitReason> commits;
    editable.SetOnTextChanged([&changes](const std::string &value) { changes.push_back(value); });
    editable.SetOnTextCommitted([&commits](const std::string &, EditableText::CommitReason reason) {
        commits.push_back(reason);
    });

    editable.SetText("programmatic");
    REQUIRE(changes.empty());
    TextInputEvent input("输入");
    editable.OnTextInput({}, input);
    REQUIRE(changes == std::vector<std::string>{"programmatic输入"});

    auto enter = Key(KeyCode::Return);
    editable.OnKeyDown({}, enter);
    editable.OnKeyboardFocusLost();
    REQUIRE(commits == std::vector{EditableText::CommitReason::Enter,
                                   EditableText::CommitReason::FocusLost});
}

TEST_CASE("UI editable text box resolves appearance without owning text state")
{
    EditableTextBoxStyle style{
        .normal = Brush::Solid(vec4(0.1f, 0.2f, 0.3f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.2f, 0.3f, 0.4f, 1.0f)),
        .focused = Brush::Solid(vec4(0.3f, 0.4f, 0.5f, 1.0f)),
        .disabled = Brush::Solid(vec4(0.05f, 0.05f, 0.05f, 1.0f)),
        .text = {.fontSize = 12.0f, .color = vec3(0.8f)},
        .contentPadding = {.top = 2.0f, .bottom = 3.0f, .left = 4.0f, .right = 5.0f},
        .minimumSize = vec2(80.0f, 24.0f),
    };
    auto textBox = CreateWidget<EditableTextBox>("abc");
    textBox->SetStyle(style);

    REQUIRE(textBox->GetText() == "abc");
    REQUIRE(textBox->GetDesiredSize().x >= 80.0f);
    REQUIRE(textBox->GetDesiredSize().y >= 24.0f);
    REQUIRE(textBox->GetCurrentBrush().tint == style.normal.tint);
    PointerEvent pointer(vec2(0.0f), MouseButton::None, {});
    textBox->OnMouseEnter({}, pointer);
    REQUIRE(textBox->GetCurrentBrush().tint == style.hovered.tint);
    textBox->SetEnabled(false);
    REQUIRE(textBox->GetCurrentBrush().tint == style.disabled.tint);
}

TEST_CASE("UI search box forwards user changes and explicit clearing")
{
    auto search = CreateWidget<SearchBox>();
    std::vector<std::string> queries;
    search->SetOnSearchTextChanged([&queries](const std::string &query) { queries.push_back(query); });

    TextInputEvent input("灯");
    search->GetEditableText()->OnTextInput({}, input);
    search->ClearSearch();

    REQUIRE(queries == std::vector<std::string>{"灯", ""});
    REQUIRE(search->GetText().empty());
}
