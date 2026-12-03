#include <catch2/catch_test_macros.hpp>

#include <Function/UI/ComboBox.h>
#include <Function/UI/DrawElementList.h>
#include <Function/UI/UISystem.h>
#include <Function/UI/Window.h>

using namespace Zafkiel;

namespace
{

class FixedComboWidget : public Widget
{
  public:
    explicit FixedComboWidget(vec2 size) : size(size) {}
    vec2 GetDesiredSize() const override { return size; }

  private:
    vec2 size;
};

class ScopedComboUISystem
{
  public:
    ScopedComboUISystem() { UISystem::Init(); }
    ~ScopedComboUISystem() { UISystem::Destroy(); }
};

void DrawComboWindow(const Ref<Window> &window)
{
    std::vector<DrawElementList> lists;
    window->DrawWindow(lists);
}

}

TEST_CASE("UI combo button toggles one popup instance and closes when disabled")
{
    ScopedComboUISystem scopedSystem;
    auto combo = CreateWidget<ComboButton>();
    combo->SetButtonContent(SingleWidgetSlot()[CreateRef<FixedComboWidget>(vec2(80.0f, 20.0f))]);
    int factoryCalls = 0;
    combo->SetPopupContentFactory([&factoryCalls]() -> Ref<Widget> {
        ++factoryCalls;
        return CreateRef<FixedComboWidget>(vec2(80.0f, 40.0f));
    });

    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[combo]);
    DrawComboWindow(window);

    REQUIRE(combo->Toggle());
    REQUIRE(combo->IsOpen());
    REQUIRE(factoryCalls == 1);
    REQUIRE_FALSE(combo->Toggle());
    REQUIRE_FALSE(combo->IsOpen());

    REQUIRE(combo->Toggle());
    REQUIRE(factoryCalls == 2);
    combo->SetEnabled(false);
    REQUIRE_FALSE(combo->IsOpen());
    REQUIRE_FALSE(combo->Toggle());
}

TEST_CASE("UI combo box validates selection against its options")
{
    auto combo = CreateWidget<ComboBox<int>>();
    combo->SetSelectedContentFactory([](const int &) -> Ref<Widget> {
        return CreateRef<FixedComboWidget>(vec2(60.0f, 20.0f));
    });
    combo->SetOptions({1, 2, 3});
    int notifications = 0;
    combo->SetOnSelectionChanged([&notifications](const int &) { ++notifications; });

    combo->SetSelectedItem(2);
    REQUIRE(combo->GetSelectedItem() == std::optional<int>(2));
    REQUIRE(notifications == 0);

    combo->SetSelectedItem(9, true);
    REQUIRE(combo->GetSelectedItem() == std::optional<int>(2));
    REQUIRE(notifications == 0);

    combo->SetOptions({1, 3});
    REQUIRE_FALSE(combo->GetSelectedItem().has_value());

    KeyEvent down(KeyCode::Down, Scancode::Down, KeyModifier::None, false);
    REQUIRE(combo->OnKeyDown({}, down).IsHandled());
    REQUIRE(combo->GetSelectedItem() == std::optional<int>(1));
    REQUIRE(notifications == 1);
    REQUIRE(combo->OnKeyDown({}, down).IsHandled());
    REQUIRE(combo->GetSelectedItem() == std::optional<int>(3));
}

TEST_CASE("UI combo box popup selection updates value and dismisses popup")
{
    ScopedComboUISystem scopedSystem;
    auto combo = CreateWidget<ComboBox<int>>();
    combo->SetEmptyContent(CreateRef<FixedComboWidget>(vec2(80.0f, 20.0f)));
    combo->SetSelectedContentFactory([](const int &) -> Ref<Widget> {
        return CreateRef<FixedComboWidget>(vec2(80.0f, 20.0f));
    });
    combo->SetOptionContentFactory([](const int &) -> Ref<Widget> {
        return CreateRef<FixedComboWidget>(vec2(80.0f, 20.0f));
    });
    combo->SetOptions({1, 2});
    int selected = 0;
    combo->SetOnSelectionChanged([&selected](const int &value) { selected = value; });

    auto window = CreateRef<Window>();
    window->SetSize(200, 140);
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[combo]);
    DrawComboWindow(window);
    REQUIRE(combo->Open());
    DrawComboWindow(window);

    UISystem::Instance().OnMouseButtonDown(window, vec2(5.0f, 45.0f), MouseButton::Left);
    REQUIRE(combo->GetSelectedItem() == std::optional<int>(2));
    REQUIRE(selected == 2);
    REQUIRE_FALSE(combo->IsOpen());
}
