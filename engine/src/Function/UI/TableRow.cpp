#include "Function/UI/TableRow.h"

namespace Zafkiel
{

void TableRow::Construct(std::string inNormalStyle, std::string inSelectedStyle)
{
    normalStyle = MoveTemp(inNormalStyle);
    selectedStyle = MoveTemp(inSelectedStyle);
    StyledButton::Construct(ButtonClickMethod::DownAndUp, nullptr, normalStyle);
}

Reply TableRow::OnMouseButtonDown(WidgetGeometry geometry, PointerEvent &event)
{
    if (event.GetEffectingButton() == MouseButton::Right && onContextMenuRequested)
    {
        if (onSelectionRequested) onSelectionRequested();
        onContextMenuRequested(event.GetPosition());
        return Reply::Handled();
    }
    if (event.GetEffectingButton() == MouseButton::Left && onSelectionRequested)
        onSelectionRequested();

    Reply reply = StyledButton::OnMouseButtonDown(geometry, event);
    if (event.GetEffectingButton() == MouseButton::Left)
    {
        reply.SetKeyboardFocus(Ref<Widget>(this));
        if (event.GetClickCount() == 2 && onActivated) onActivated();
    }
    return reply;
}

TableRow *TableRow::SetSelected(bool inSelected)
{
    selected = inSelected;
    SetStyleName(selected ? selectedStyle : normalStyle);
    return this;
}

}
