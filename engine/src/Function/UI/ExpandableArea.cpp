#include "Function/UI/ExpandableArea.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/UISystem.h"

namespace Zafkiel
{
namespace
{
class ExpansionArrow : public Widget
{
  public:
    bool expanded = true;
    vec2 GetDesiredSize() const override { return vec2(12); }
    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &draws,
                                WidgetGeometryList &, uint32 layer) override
    {
        const auto theme = ResolveTheme();
        const auto *style = theme ? theme->FindStyle<ExpandableAreaStyle>("ExpandableArea") : nullptr;
        const vec4 color = style ? style->indicatorColor : vec4(0.8f, 0.82f, 0.86f, 1);
        const auto center = geometry.Center();
        for (int i = 0; i < 5; ++i)
        {
            const float offset = static_cast<float>(std::abs(i - 2));
            const vec2 point = expanded ? vec2(i * 2 - 4, 2 - offset * 2) : vec2(2 - offset * 2, i * 2 - 4);
            draws.AddQuad(layer, center + point - vec2(1), center + point + vec2(1), color);
        }
        return layer;
    }
};
}

void ExpandableArea::Construct(Ref<Widget> header, Ref<Widget> content, bool value, std::string headerStyle)
{
    expanded = value;
    body = MoveTemp(content);
    auto indicator = CreateRef<ExpansionArrow>();
    indicator->expanded = expanded;
    arrow = indicator;
    auto title = CreateWidget<Panel>();
    title->SetLayoutRule(LayoutRule::Horizontal)->SetSpace({.horizontal = 6});
    title->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto).SetVerticalAlignmentRule(VerticalAlignmentRule::Center)[arrow]);
    title->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow).SetVerticalAlignmentRule(VerticalAlignmentRule::Center)[header]);
    headerButton = CreateWidget<StyledButton>(ButtonClickMethod::DownAndUp, nullptr, MoveTemp(headerStyle));
    headerButton->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[title]);
    headerButton->SetOnClicked([this] {
        SetExpanded(!expanded);
        return Reply::Handled().SetKeyboardFocus(this);
    });
    layout = CreateWidget<Panel>();
    layout->SetLayoutRule(LayoutRule::Vertical);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[headerButton]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[expanded ? body : Ref<Widget>{}]);
    SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[layout]);
}

void ExpandableArea::SetExpanded(bool value)
{
    if (expanded == value) return;
    if (!value && body && UISystem::IsInitialized()) UISystem::Instance().ClearWidgetInteraction(body);
    expanded = value;
    arrow.As<ExpansionArrow>()->expanded = value;
    layout->GetChild(1).widget = expanded ? body : Ref<Widget>{};
    if (onExpansionChanged) onExpansionChanged(expanded);
}

void ExpandableArea::SetBody(Ref<Widget> value)
{
    if (body && UISystem::IsInitialized()) UISystem::Instance().ClearWidgetInteraction(body);
    body = MoveTemp(value);
    layout->GetChild(1).widget = expanded ? body : Ref<Widget>{};
}

Reply ExpandableArea::OnKeyDown(WidgetGeometry, KeyEvent &event)
{
    if (event.GetKeyCode() == KeyCode::Return || event.GetKeyCode() == KeyCode::Space) SetExpanded(!expanded);
    else if (event.GetKeyCode() == KeyCode::Left) SetExpanded(false);
    else if (event.GetKeyCode() == KeyCode::Right) SetExpanded(true);
    else return Reply::Unhandled();
    return Reply::Handled();
}
}
