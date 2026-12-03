#include <catch2/catch_test_macros.hpp>

#include <Function/UI/CheckBox.h>
#include <Function/UI/DrawElementList.h>
#include <Function/UI/StyledCheckBox.h>
#include <Function/UI/UISystem.h>
#include <Function/UI/WidgetGeometryList.h>

using namespace Zafkiel;

namespace
{

class FixedCheckBoxContent : public Widget
{
  public:
    explicit FixedCheckBoxContent(vec2 size) : size(size) {}
    vec2 GetDesiredSize() const override { return size; }

  private:
    vec2 size;
};

class ScopedCheckBoxUISystem
{
  public:
    ScopedCheckBoxUISystem() { UISystem::Init(); }
    ~ScopedCheckBoxUISystem() { UISystem::Destroy(); }
};

}

TEST_CASE("UI check box toggles state and notifies only for user activation")
{
    ScopedCheckBoxUISystem scopedSystem;
    auto checkBox = CreateWidget<CheckBox>(CheckBoxState::Undetermined);
    std::vector<CheckBoxState> changes;
    checkBox->SetOnCheckStateChanged([&changes](CheckBoxState state) { changes.push_back(state); });

    checkBox->SetCheckState(CheckBoxState::Unchecked);
    REQUIRE(changes.empty());

    WidgetPath path;
    path.Add({checkBox, {.size = vec2(30.0f, 20.0f)}});
    PointerEvent down(vec2(5.0f), MouseButton::Left, {MouseButton::Left});
    UISystem::Instance().ProcessReply(checkBox->OnMouseButtonDown(path.widgets[0].widgetGeometry, down), path, &down);
    PointerEvent up(vec2(5.0f), MouseButton::Left, {});
    UISystem::Instance().ProcessReply(checkBox->OnMouseButtonUp(path.widgets[0].widgetGeometry, up), path, &up);

    REQUIRE(checkBox->GetCheckState() == CheckBoxState::Checked);
    REQUIRE(changes == std::vector{CheckBoxState::Checked});
}

TEST_CASE("UI disabled check box does not change state")
{
    auto checkBox = CreateWidget<CheckBox>();
    checkBox->SetEnabled(false);
    PointerEvent down(vec2(5.0f), MouseButton::Left, {MouseButton::Left});

    REQUIRE_FALSE(checkBox->OnMouseButtonDown({.size = vec2(20.0f)}, down).IsHandled());
    REQUIRE_FALSE(checkBox->IsChecked());
}

TEST_CASE("UI styled check box separates indicator layout from functional content")
{
    CheckBoxStyle style{
        .unchecked = {.normal = Brush::Solid(vec4(0.1f, 0.0f, 0.0f, 1.0f))},
        .checked = {.normal = Brush::Solid(vec4(0.0f, 0.8f, 0.0f, 1.0f))},
        .undetermined = {.normal = Brush::Solid(vec4(0.8f, 0.6f, 0.0f, 1.0f))},
        .contentPadding = {.top = 2.0f, .bottom = 3.0f, .left = 4.0f, .right = 5.0f},
        .indicatorSize = vec2(14.0f, 12.0f),
        .indicatorContentSpacing = 6.0f,
    };
    auto checkBox = CreateWidget<StyledCheckBox>(CheckBoxState::Checked);
    checkBox->SetStyle(style);
    checkBox->SetContent(SingleWidgetSlot()
        .SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Center)
        [CreateRef<FixedCheckBoxContent>(vec2(20.0f, 8.0f))]);

    REQUIRE(checkBox->GetDesiredSize() == vec2(49.0f, 17.0f));
    REQUIRE(checkBox->GetCurrentIndicatorBrush().tint == vec4(0.0f, 0.8f, 0.0f, 1.0f));

    const WidgetGeometry geometry{.size = vec2(60.0f, 24.0f), .position = vec2(10.0f, 20.0f)};
    REQUIRE(checkBox->GetIndicatorGeometry(geometry).position == vec2(14.0f, 25.5f));
    REQUIRE(checkBox->GetIndicatorGeometry(geometry).size == vec2(14.0f, 12.0f));

    std::vector<ArrangedWidget> children;
    checkBox->ArrangeChildren(geometry, children);
    REQUIRE(children.size() == 1);
    REQUIRE(children[0].widgetGeometry.position == vec2(34.0f, 27.5f));
    REQUIRE(children[0].widgetGeometry.size == vec2(20.0f, 8.0f));
}
