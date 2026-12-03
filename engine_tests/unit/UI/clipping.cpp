#include <catch2/catch_test_macros.hpp>
#include <Function/UI/Clipping.h>

using namespace Zafkiel;

TEST_CASE("UI clipping states intersect, deduplicate and restore")
{
    ClipManager manager;
    manager.Reset({vec2(0.0f, 0.0f), vec2(100.0f, 100.0f)});

    const ClipStateId first = manager.PushClip({vec2(20.0f, 10.0f), vec2(120.0f, 80.0f)});
    REQUIRE((manager.GetCurrentClipState().rect == ClipRect{vec2(20.0f, 10.0f), vec2(100.0f, 80.0f)}));

    manager.PopClip();
    const ClipStateId repeated = manager.PushClip({vec2(20.0f, 10.0f), vec2(120.0f, 80.0f)});
    REQUIRE(repeated == first);

    manager.PushClip({vec2(40.0f, 30.0f), vec2(60.0f, 50.0f)});
    REQUIRE(manager.GetCurrentClipState().rect.Contains(vec2(40.0f, 30.0f)));
    REQUIRE_FALSE(manager.GetCurrentClipState().rect.Contains(vec2(60.0f, 50.0f)));

    manager.PopClip();
    REQUIRE(manager.GetCurrentClipStateId() == first);
}

TEST_CASE("UI clipping represents disjoint intersections as empty")
{
    ClipManager manager;
    manager.Reset({vec2(0.0f, 0.0f), vec2(50.0f, 50.0f)});
    manager.PushClip({vec2(60.0f, 60.0f), vec2(80.0f, 80.0f)});

    REQUIRE(manager.IsCurrentClipEmpty());
}
