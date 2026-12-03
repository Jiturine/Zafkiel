#include <catch2/catch_test_macros.hpp>

#include <Function/UI/CompoundWidget.h>
#include <Function/UI/DrawElementList.h>
#include <Function/UI/LayoutUtils.h>
#include <Function/UI/ScrollView.h>
#include <Function/UI/Splitter.h>
#include <Function/UI/Image.h>
#include <Function/UI/WidgetGeometryList.h>

using namespace Zafkiel;

namespace
{

class FixedSizeWidget : public Widget
{
  public:
    explicit FixedSizeWidget(vec2 desiredSize) : desiredSize(desiredSize) {}

    vec2 GetDesiredSize() const override { return desiredSize; }

    void SetDesiredSize(vec2 size) { desiredSize = size; }

  private:
    vec2 desiredSize;
};

class GeometryWidget : public FixedSizeWidget
{
  public:
    using FixedSizeWidget::FixedSizeWidget;

    uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList,
                                WidgetGeometryList &widgetGeometryList, uint32 layerId) override
    {
        widgetGeometryList.AddWidgetGeometry(this, allocatedGeometry, drawElementList.GetCurrentClipState().rect, layerId);
        return layerId;
    }
};

}

TEST_CASE("UI single-child layout never produces negative size")
{
    auto child = CreateRef<FixedSizeWidget>(vec2(10.0f));
    SingleWidgetSlot slot;
    slot.SetSizeRule(SizeRule::Grow)
        .SetPadding({.top = 20.0f, .bottom = 20.0f, .left = 20.0f, .right = 20.0f})[child];

    ArrangedWidget arranged = LayoutUtils::ArrangeSingleChild(
        slot, WidgetGeometry{.size = vec2(10.0f), .position = vec2(5.0f)});

    REQUIRE(arranged.widget == child);
    REQUIRE(arranged.widgetGeometry.size == vec2(0.0f));
}

TEST_CASE("UI compound widget supports an empty content slot")
{
    auto widget = CreateRef<CompoundWidget>();
    std::vector<ArrangedWidget> children;

    widget->ArrangeChildren(WidgetGeometry{.size = vec2(100.0f)}, children);

    REQUIRE(children.empty());
    REQUIRE(widget->GetDesiredSize() == vec2(0.0f));
}

TEST_CASE("UI splitter supports empty children and zero factors")
{
    auto splitter = CreateWidget<Splitter>(LayoutRule::Horizontal);
    std::vector<ArrangedWidget> arranged;

    splitter->ArrangeChildren(WidgetGeometry{.size = vec2(100.0f, 40.0f)}, arranged);
    REQUIRE(arranged.empty());

    auto first = CreateRef<FixedSizeWidget>(vec2(10.0f));
    auto second = CreateRef<FixedSizeWidget>(vec2(10.0f));
    splitter->AddChild(Splitter::Slot().SetSizeFactor(0.0f)[first]);
    splitter->AddChild(Splitter::Slot().SetSizeFactor(0.0f)[second]);

    splitter->ArrangeChildren(WidgetGeometry{.size = vec2(105.0f, 40.0f)}, arranged);

    REQUIRE(arranged.size() == 2);
    REQUIRE(arranged[0].widgetGeometry.size == vec2(50.0f, 40.0f));
    REQUIRE(arranged[1].widgetGeometry.size == vec2(50.0f, 40.0f));
}

TEST_CASE("UI scroll view safely arranges empty content")
{
    auto scrollView = CreateWidget<ScrollView>();
    std::vector<ArrangedWidget> arranged;

    scrollView->ArrangeChildren({.size = vec2(100.0f, 80.0f)}, arranged);

    REQUIRE(arranged.empty());
    REQUIRE(scrollView->GetDesiredSize() == vec2(0.0f));
}

TEST_CASE("UI scroll view fills viewport width and offsets overflowing content")
{
    auto child = CreateRef<FixedSizeWidget>(vec2(40.0f, 200.0f));
    auto scrollView = CreateWidget<ScrollView>();
    scrollView->SetContent(SingleWidgetSlot()[child]);
    scrollView->SetScrollOffset(50.0f);

    std::vector<ArrangedWidget> arranged;
    scrollView->ArrangeChildren(
        {.size = vec2(100.0f, 80.0f), .position = vec2(10.0f, 20.0f)}, arranged);

    REQUIRE(arranged.size() == 1);
    REQUIRE(arranged[0].widgetGeometry.size == vec2(100.0f, 200.0f));
    REQUIRE(arranged[0].widgetGeometry.position == vec2(10.0f, -30.0f));
}

TEST_CASE("UI scroll view clamps offsets after content shrinks")
{
    auto child = CreateRef<FixedSizeWidget>(vec2(40.0f, 200.0f));
    auto scrollView = CreateWidget<ScrollView>();
    scrollView->SetContent(SingleWidgetSlot()[child]);
    scrollView->SetScrollOffset(120.0f);

    child->SetDesiredSize(vec2(40.0f, 60.0f));
    std::vector<ArrangedWidget> arranged;
    scrollView->ArrangeChildren(
        {.size = vec2(100.0f, 80.0f), .position = vec2(10.0f, 20.0f)}, arranged);

    REQUIRE(arranged[0].widgetGeometry.size == vec2(100.0f, 80.0f));
    REQUIRE(arranged[0].widgetGeometry.position == vec2(10.0f, 20.0f));
    REQUIRE(scrollView->GetScrollOffset() == 0.0f);
}

TEST_CASE("UI scroll view handles wheel only when its offset changes")
{
    auto child = CreateRef<FixedSizeWidget>(vec2(40.0f, 200.0f));
    auto scrollView = CreateWidget<ScrollView>();
    scrollView->SetContent(SingleWidgetSlot()[child]);
    scrollView->SetWheelScrollAmount(25.0f);
    const WidgetGeometry geometry{.size = vec2(100.0f, 80.0f)};

    PointerEvent down(vec2(0.0f), MouseButton::None, {});
    down.SetDeltaWheel(vec2(0.0f, -1.0f));
    REQUIRE(scrollView->OnMouseWheel(geometry, down).IsHandled());
    REQUIRE(scrollView->GetScrollOffset() == 25.0f);

    scrollView->SetScrollOffset(120.0f);
    REQUIRE_FALSE(scrollView->OnMouseWheel(geometry, down).IsHandled());
    REQUIRE(scrollView->GetScrollOffset() == 120.0f);

    PointerEvent up(vec2(0.0f), MouseButton::None, {});
    up.SetDeltaWheel(vec2(0.0f, 10.0f));
    REQUIRE(scrollView->OnMouseWheel(geometry, up).IsHandled());
    REQUIRE(scrollView->GetScrollOffset() == 0.0f);

    child->SetDesiredSize(vec2(40.0f, 60.0f));
    REQUIRE_FALSE(scrollView->OnMouseWheel(geometry, down).IsHandled());
}

TEST_CASE("UI scroll view clips child hit-test geometry to its viewport")
{
    auto child = CreateRef<GeometryWidget>(vec2(40.0f, 200.0f));
    auto scrollView = CreateWidget<ScrollView>();
    scrollView->SetContent(SingleWidgetSlot()[child]);
    scrollView->SetScrollOffset(50.0f);

    DrawElementList drawElements;
    drawElements.ResetClipping({vec2(0.0f), vec2(1000.0f)});
    WidgetGeometryList geometries;
    scrollView->Draw(
        {.size = vec2(100.0f, 80.0f), .position = vec2(10.0f, 20.0f)},
        drawElements,
        geometries,
        nullptr,
        0);

    const auto &elements = geometries.GetElements();
    REQUIRE(elements.size() == 2);
    REQUIRE(elements[1].widget == child);
    REQUIRE(elements[1].widgetGeometry.position == vec2(10.0f, -30.0f));
    REQUIRE(elements[1].clipRect == ClipRect::FromGeometry(vec2(10.0f, 20.0f), vec2(100.0f, 80.0f)));
    REQUIRE_FALSE(elements[1].clipRect.Contains(vec2(10.0f, 10.0f)));
}

TEST_CASE("UI image safely supports an unset render texture")
{
    auto image = CreateWidget<Image>();
    REQUIRE(image->GetDesiredSize() == vec2(0.0f));

    DrawElementList drawElements;
    drawElements.ResetClipping({vec2(0.0f), vec2(100.0f)});
    WidgetGeometryList geometries;
    REQUIRE(image->Draw({.size = vec2(50.0f)}, drawElements, geometries, nullptr, 0) == 0);
}

TEST_CASE("UI image maps display coordinates through its texture Y flip")
{
    auto image = CreateWidget<Image>();
    REQUIRE(image->MapDisplayUVToTextureUV({0.25f, 0.2f}) == vec2(0.25f, 0.2f));
    image->SetFlipTextureY(true);
    REQUIRE(image->MapDisplayUVToTextureUV({0.25f, 0.2f}) == vec2(0.25f, 0.8f));
}
