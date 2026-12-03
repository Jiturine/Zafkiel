#include <catch2/catch_test_macros.hpp>

#include <Function/UI/DrawElementList.h>
#include <Function/UI/MenuItem.h>
#include <Function/UI/Panel.h>
#include <Function/UI/UISystem.h>
#include <Function/UI/WidgetGeometryList.h>
#include <Function/UI/Window.h>

using namespace Zafkiel;

namespace
{

class FixedMenuWidget : public Widget
{
  public:
    explicit FixedMenuWidget(vec2 size) : size(size) {}

    vec2 GetDesiredSize() const override { return size; }

    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElements,
                                WidgetGeometryList &geometries, uint32 layerId) override
    {
        geometries.AddWidgetGeometry(this, geometry, drawElements.GetCurrentClipState().rect, layerId);
        return layerId;
    }

  private:
    vec2 size;
};

class ScopedUISystem
{
  public:
    ScopedUISystem() { UISystem::Init(); }
    ~ScopedUISystem() { UISystem::Destroy(); }
};

void DrawWindow(const Ref<Window> &window)
{
    std::vector<DrawElementList> lists;
    window->DrawWindow(lists);
}

}

TEST_CASE("UI menu item executes its action and dismisses the popup chain")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(200, 120);
    auto owner = CreateRef<FixedMenuWidget>(vec2(40.0f, 20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    int executions = 0;
    auto item = CreateWidget<MenuItem>(UIAction{.execute = [&executions]() { ++executions; }});
    item->SetContent(SingleWidgetSlot()[CreateRef<FixedMenuWidget>(vec2(80.0f, 24.0f))]);
    PopupHandle popup = UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = item,
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    DrawWindow(window);

    WidgetPath path = UISystem::Instance().LocateWidgetsInWindow(window, vec2(5.0f, 25.0f));
    PointerEvent down(vec2(5.0f, 25.0f), MouseButton::Left, {MouseButton::Left});
    UISystem::Instance().ProcessReply(item->OnMouseButtonDown(item->GetPaintGeometry(), down), path, &down);
    PointerEvent up(vec2(5.0f, 25.0f), MouseButton::Left, {});
    UISystem::Instance().ProcessReply(item->OnMouseButtonUp(item->GetPaintGeometry(), up), path, &up);

    REQUIRE(executions == 1);
    REQUIRE_FALSE(popup.IsOpen());
}

TEST_CASE("UI disabled menu item does not execute")
{
    ScopedUISystem scopedSystem;
    int executions = 0;
    auto item = CreateWidget<MenuItem>(UIAction{
        .execute = [&executions]() { ++executions; },
        .canExecute = []() { return false; },
    });
    PointerEvent event(vec2(0.0f), MouseButton::Left, {MouseButton::Left});

    REQUIRE(item->OnMouseButtonDown({.size = vec2(10.0f)}, event).IsHandled());
    REQUIRE(executions == 0);
}

TEST_CASE("UI menu item opens a submenu and a sibling without submenu closes it")
{
    ScopedUISystem scopedSystem;
    auto window = CreateRef<Window>();
    window->SetSize(300, 180);
    auto owner = CreateRef<FixedMenuWidget>(vec2(40.0f, 20.0f));
    window->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Auto)
        .SetHorizontalAlignmentRule(HorizontalAlignmentRule::Left)
        .SetVerticalAlignmentRule(VerticalAlignmentRule::Top)[owner]);
    DrawWindow(window);

    auto submenuItem = CreateWidget<MenuItem>(UIAction{}, []() -> Ref<Widget> {
        return CreateRef<FixedMenuWidget>(vec2(50.0f, 30.0f));
    });
    submenuItem->SetContent(SingleWidgetSlot()[CreateRef<FixedMenuWidget>(vec2(80.0f, 24.0f))]);
    auto sibling = CreateWidget<MenuItem>(UIAction{.execute = []() {}});
    sibling->SetContent(SingleWidgetSlot()[CreateRef<FixedMenuWidget>(vec2(80.0f, 24.0f))]);
    auto menu = CreateWidget<Panel>();
    menu->SetLayoutRule(LayoutRule::Vertical)
        ->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[submenuItem])
        ->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[sibling]);
    UISystem::Instance().OpenPopup(window, {
        .owner = owner,
        .content = menu,
        .anchorGeometry = owner->GetPaintGeometry(),
    });
    DrawWindow(window);

    PointerEvent move(vec2(5.0f, 25.0f), MouseButton::None, {});
    submenuItem->OnMouseEnter(submenuItem->GetPaintGeometry(), move);
    REQUIRE(submenuItem->IsSubMenuOpen());
    DrawWindow(window);

    sibling->OnMouseEnter(sibling->GetPaintGeometry(), move);
    REQUIRE_FALSE(submenuItem->IsSubMenuOpen());
}
