#include <catch2/catch_test_macros.hpp>

#include <Function/UI/DrawElementList.h>
#include <Function/UI/StyledButton.h>
#include <Function/UI/StyledBox.h>
#include <Function/UI/StyledText.h>
#include <Function/UI/Splitter.h>
#include <Function/UI/Theme.h>
#include <Function/UI/UISystem.h>
#include <Function/UI/WidgetGeometryList.h>
#include <Function/UI/Window.h>

using namespace Zafkiel;

namespace
{

class FixedStyleContent : public Widget
{
  public:
    explicit FixedStyleContent(vec2 size) : size(size) {}
    vec2 GetDesiredSize() const override { return size; }

  private:
    vec2 size;
};

class ScopedStyleUISystem
{
  public:
    ScopedStyleUISystem() { UISystem::Init(); }
    ~ScopedStyleUISystem() { UISystem::Destroy(); }
};

const DrawElementList::QuadElement &GetOnlyQuad(DrawElementList &list)
{
    list.GenerateBatches();
    const auto &batches = list.GetBatches();
    REQUIRE(batches.size() == 1);
    REQUIRE(batches[0].elements.size() == 1);
    return batches[0].elements[0].As<DrawElementList::QuadElement>();
}

}

TEST_CASE("UI theme resolves typed styles through its parent")
{
    auto parent = CreateRef<Theme>();
    parent->SetStyle<ButtonStyle>("Primary", {
        .normal = Brush::Solid(vec4(0.1f, 0.2f, 0.3f, 1.0f)),
    });
    auto child = CreateRef<Theme>(parent);

    REQUIRE(child->FindStyle<ButtonStyle>("Primary") != nullptr);
    REQUIRE(child->FindStyle<ButtonStyle>("Primary")->normal.tint == vec4(0.1f, 0.2f, 0.3f, 1.0f));
    REQUIRE(child->FindStyle<ButtonStyle>("Missing") == nullptr);
}

TEST_CASE("UI widgets inherit their window theme and may override it for a subtree")
{
    ScopedStyleUISystem scopedSystem;
    auto windowTheme = CreateRef<Theme>();
    windowTheme->SetStyle<ButtonStyle>("Contextual", {
        .normal = Brush::Solid(vec4(0.1f, 0.2f, 0.3f, 1.0f)),
    });
    auto localTheme = CreateRef<Theme>(windowTheme);
    localTheme->SetStyle<ButtonStyle>("Contextual", {
        .normal = Brush::Solid(vec4(0.7f, 0.8f, 0.9f, 1.0f)),
    });

    auto button = CreateWidget<StyledButton>(ButtonClickMethod::DownAndUp, nullptr, "Contextual");
    auto window = CreateRef<Window>();
    window->SetSize(100, 40);
    window->SetTheme(windowTheme);
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[button]);

    std::vector<DrawElementList> lists;
    window->DrawWindow(lists);
    REQUIRE(button->GetCurrentBrush().tint == vec4(0.1f, 0.2f, 0.3f, 1.0f));

    button->SetTheme(localTheme);
    lists.clear();
    window->DrawWindow(lists);
    REQUIRE(button->GetCurrentBrush().tint == vec4(0.7f, 0.8f, 0.9f, 1.0f));
}

TEST_CASE("UI styled button selects brushes for interaction states")
{
    auto theme = CreateRef<Theme>();
    theme->SetStyle<ButtonStyle>("Test", {
        .normal = Brush::Solid(vec4(0.1f, 0.0f, 0.0f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.2f, 0.0f, 0.0f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.3f, 0.0f, 0.0f, 1.0f)),
        .disabled = Brush::Solid(vec4(0.4f, 0.0f, 0.0f, 1.0f)),
    });
    auto button = CreateWidget<StyledButton>(ButtonClickMethod::DownAndUp, theme, "Test");
    PointerEvent event(vec2(1.0f), MouseButton::None, {});

    REQUIRE(button->GetCurrentBrush().tint == vec4(0.1f, 0.0f, 0.0f, 1.0f));
    button->OnMouseEnter({}, event);
    REQUIRE(button->GetCurrentBrush().tint == vec4(0.2f, 0.0f, 0.0f, 1.0f));
    button->Press();
    REQUIRE(button->GetCurrentBrush().tint == vec4(0.3f, 0.0f, 0.0f, 1.0f));
    button->SetEnabled(false);
    REQUIRE_FALSE(button->IsPressed());
    REQUIRE(button->GetCurrentBrush().tint == vec4(0.4f, 0.0f, 0.0f, 1.0f));
}

TEST_CASE("UI styled button applies style padding and draws behind content")
{
    ButtonStyle style{
        .normal = Brush::Solid(vec4(0.25f, 0.5f, 0.75f, 1.0f)),
        .contentPadding = {.top = 3.0f, .bottom = 4.0f, .left = 5.0f, .right = 6.0f},
        .pressedContentPadding = {.top = 4.0f, .bottom = 3.0f, .left = 5.0f, .right = 6.0f},
        .minimumSize = vec2(40.0f, 20.0f),
    };
    auto button = CreateWidget<StyledButton>();
    button->SetStyle(style);
    button->SetContent(SingleWidgetSlot()[CreateRef<FixedStyleContent>(vec2(10.0f, 5.0f))]);

    REQUIRE(button->GetDesiredSize() == vec2(40.0f, 20.0f));

    std::vector<ArrangedWidget> children;
    button->ArrangeChildren({.size = vec2(50.0f, 30.0f), .position = vec2(2.0f, 7.0f)}, children);
    REQUIRE(children.size() == 1);
    REQUIRE(children[0].widgetGeometry.position == vec2(7.0f, 10.0f));
    REQUIRE(children[0].widgetGeometry.size == vec2(39.0f, 23.0f));

    DrawElementList drawElements;
    drawElements.ResetClipping(ClipRect::FromGeometry(vec2(0.0f), vec2(100.0f)));
    WidgetGeometryList geometries;
    button->Draw({.size = vec2(50.0f, 30.0f), .position = vec2(2.0f, 7.0f)},
                 drawElements, geometries, nullptr, 0);
    const auto &quad = GetOnlyQuad(drawElements);
    REQUIRE(quad.layerId == 0);
    REQUIRE(quad.color == vec4(0.25f, 0.5f, 0.75f, 1.0f));
}

TEST_CASE("UI styled box resolves background and layout from its theme")
{
    auto theme = CreateRef<Theme>();
    theme->SetStyle<BoxStyle>("Panel", {
        .background = Brush::Solid(vec4(0.2f, 0.3f, 0.4f, 1.0f)),
        .contentPadding = {.top = 2.0f, .bottom = 3.0f, .left = 4.0f, .right = 5.0f},
        .minimumSize = vec2(40.0f, 20.0f),
    });
    auto box = CreateWidget<StyledBox>("Panel", theme);
    box->SetContent(SingleWidgetSlot()[CreateRef<FixedStyleContent>(vec2(10.0f, 5.0f))]);

    REQUIRE(box->GetDesiredSize() == vec2(40.0f, 20.0f));
    REQUIRE(box->GetResolvedStyle()->background.tint == vec4(0.2f, 0.3f, 0.4f, 1.0f));

    std::vector<ArrangedWidget> children;
    box->ArrangeChildren({.size = vec2(50.0f, 30.0f), .position = vec2(1.0f, 2.0f)}, children);
    REQUIRE(children.size() == 1);
    REQUIRE(children[0].widgetGeometry.position == vec2(5.0f, 4.0f));
    REQUIRE(children[0].widgetGeometry.size == vec2(41.0f, 25.0f));
}

TEST_CASE("UI styled text resolves semantic text styles")
{
    auto theme = CreateRef<Theme>();
    theme->SetStyle<TextStyle>("Heading", {
        .fontSize = 20.0f,
        .color = vec3(0.4f, 0.5f, 0.6f),
    });
    auto text = CreateWidget<StyledText>("Heading", "Heading", theme);

    REQUIRE(text->GetResolvedStyle() != nullptr);
    REQUIRE(text->GetResolvedStyle()->fontSize == 20.0f);
    REQUIRE(text->GetDesiredSize().y == 30.0f);
}

TEST_CASE("UI styled box draws a themed border and reserves its width", "[ui][style]")
{
    auto theme = CreateRef<Theme>();
    theme->SetStyle<BoxStyle>("Bordered", {
        .contentPadding = {.top = 1.0f, .bottom = 2.0f, .left = 3.0f, .right = 4.0f},
        .border = Brush::Solid(vec4(0.8f, 0.2f, 0.1f, 1.0f)),
        .borderWidth = 2.0f,
    });
    auto box = CreateWidget<StyledBox>("Bordered", theme);
    auto child = CreateRef<FixedStyleContent>(vec2(10.0f, 6.0f));
    box->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[child]);
    REQUIRE(box->GetDesiredSize() == vec2(21.0f, 13.0f));

    DrawElementList elements;
    elements.ResetClipping(ClipRect::FromGeometry(vec2(0.0f), vec2(200.0f)));
    WidgetGeometryList geometries;
    box->Draw({.size = vec2(100.0f, 60.0f), .position = vec2(10.0f, 20.0f)}, elements, geometries, nullptr, 0);
    REQUIRE(child->GetPaintGeometry().position == vec2(15.0f, 23.0f));
    REQUIRE(child->GetPaintGeometry().size == vec2(89.0f, 53.0f));
    elements.GenerateBatches();
    REQUIRE(elements.GetBatches().size() == 1);
    const auto &quads = elements.GetBatches().front().elements;
    REQUIRE(quads.size() == 4);
    const auto &top = quads[0].As<DrawElementList::QuadElement>();
    REQUIRE(top.color == vec4(0.8f, 0.2f, 0.1f, 1.0f));
    REQUIRE(top.quadPosMin == vec2(10.0f, 20.0f));
    REQUIRE(top.quadPosMax == vec2(110.0f, 22.0f));

    // 极小面板也不能生成负尺寸边框或子控件。
    elements.Clear();
    box->Draw({.size = vec2(2.0f, 1.0f)}, elements, geometries, nullptr, 0);
    REQUIRE(child->GetPaintGeometry().size == vec2(0.0f));
    elements.GenerateBatches();
    for (const auto &batch : elements.GetBatches())
        for (const auto &element : batch.elements)
        {
            const auto &quad = element.As<DrawElementList::QuadElement>();
            REQUIRE(quad.quadPosMax.x >= quad.quadPosMin.x);
            REQUIRE(quad.quadPosMax.y >= quad.quadPosMin.y);
        }
}

TEST_CASE("UI splitter themes control handle layout hit width and interaction colors", "[ui][style]")
{
    auto theme = CreateRef<Theme>();
    theme->SetStyle<SplitterStyle>("Custom", {
        .normal = Brush::Solid(vec4(0.1f, 0.0f, 0.0f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.2f, 0.0f, 0.0f, 1.0f)),
        .resizing = Brush::Solid(vec4(0.3f, 0.0f, 0.0f, 1.0f)),
        .handleSize = 8.0f,
        .hitDetectionSize = 16.0f,
    });
    auto splitter = CreateWidget<Splitter>(LayoutRule::Horizontal, "Custom");
    splitter->SetTheme(theme);
    splitter->AddChild(Splitter::Slot()[CreateRef<FixedStyleContent>(vec2(10.0f))]);
    splitter->AddChild(Splitter::Slot()[CreateRef<FixedStyleContent>(vec2(10.0f))]);
    REQUIRE(splitter->GetDesiredSize() == vec2(28.0f, 10.0f));
    const WidgetGeometry geometry{.size = vec2(108.0f, 40.0f)};
    std::vector<ArrangedWidget> children;
    splitter->ArrangeChildren(geometry, children);
    REQUIRE(children[0].widgetGeometry.size == vec2(50.0f, 40.0f));
    REQUIRE(children[1].widgetGeometry.position == vec2(58.0f, 0.0f));
    REQUIRE(splitter->GetHandleIndexUnderMouse(vec2(47.0f, 20.0f), children) == 0);
    REQUIRE(splitter->GetHandleIndexUnderMouse(vec2(47.0f, 50.0f), children) == -1);

    auto drawColor = [&]() {
        DrawElementList elements;
        elements.ResetClipping(ClipRect::FromGeometry(vec2(0.0f), vec2(200.0f)));
        WidgetGeometryList geometries;
        splitter->Draw(geometry, elements, geometries, nullptr, 0);
        REQUIRE(geometries.GetElements().front().widget == splitter);
        const auto &quad = GetOnlyQuad(elements);
        REQUIRE(quad.quadPosMin == vec2(50.0f, 0.0f));
        REQUIRE(quad.quadPosMax == vec2(58.0f, 40.0f));
        return quad.color;
    };
    REQUIRE(drawColor() == vec4(0.1f, 0.0f, 0.0f, 1.0f));
    PointerEvent pointer(vec2(54.0f, 20.0f), MouseButton::Left, {});
    splitter->OnMouseMove(geometry, pointer);
    REQUIRE(drawColor() == vec4(0.2f, 0.0f, 0.0f, 1.0f));
    REQUIRE(splitter->OnMouseButtonDown(geometry, pointer).IsHandled());
    REQUIRE(drawColor() == vec4(0.3f, 0.0f, 0.0f, 1.0f));
    REQUIRE(splitter->OnMouseButtonUp(geometry, pointer).IsHandled());
    splitter->OnMouseLeave(geometry, pointer);
    REQUIRE(drawColor() == vec4(0.1f, 0.0f, 0.0f, 1.0f));

    splitter->SetStyle({.handleSize = 12.0f});
    REQUIRE(splitter->GetResolvedStyle().handleSize == 12.0f);
    splitter->ClearStyleOverride();
    REQUIRE(splitter->GetResolvedStyle().handleSize == 8.0f);
}
