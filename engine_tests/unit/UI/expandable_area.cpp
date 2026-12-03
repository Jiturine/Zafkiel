#include <catch2/catch_test_macros.hpp>
#include "Function/UI/ExpandableArea.h"

using namespace Zafkiel;

TEST_CASE("ExpandableArea removes collapsed body from layout and handles expansion keys", "[ui]")
{
    auto header = CreateWidget<Panel>();
    header->SetSize(vec2(120, 24));
    auto body = CreateWidget<Panel>();
    body->SetSize(vec2(120, 90));
    auto area = CreateWidget<ExpandableArea>(header, body);
    const auto height = area->GetDesiredSize().y;
    int changes = 0;
    area->SetOnExpansionChanged([&](bool) { ++changes; });
    REQUIRE(area->IsExpanded());
    area->SetExpanded(false);
    REQUIRE_FALSE(area->IsExpanded());
    REQUIRE(height - area->GetDesiredSize().y == 90);
    area->SetExpanded(false);
    REQUIRE(changes == 1);
    KeyEvent expand(KeyCode::Right, Scancode::Right, KeyModifier::None, false);
    REQUIRE(area->OnKeyDown({}, expand).IsHandled());
    REQUIRE(area->IsExpanded());
    REQUIRE(changes == 2);
    KeyEvent toggle(KeyCode::Return, Scancode::Return, KeyModifier::None, false);
    REQUIRE(area->OnKeyDown({}, toggle).IsHandled());
    REQUIRE_FALSE(area->IsExpanded());
    auto replacement = CreateWidget<Panel>();
    replacement->SetSize(vec2(100, 40));
    area->SetBody(replacement);
    area->SetExpanded(true);
    REQUIRE(height - area->GetDesiredSize().y == 50);
}
