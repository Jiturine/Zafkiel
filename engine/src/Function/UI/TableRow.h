#pragma once

#include "Function/UI/StyledButton.h"

namespace Zafkiel
{

class TableRow : public StyledButton
{
  public:
    void Construct(std::string normalStyle = "TableRow", std::string selectedStyle = "TableRow.Selected");

    Reply OnMouseButtonDown(WidgetGeometry geometry, PointerEvent &event) override;

    TableRow *SetSelected(bool selected);
    bool IsSelected() const { return selected; }
    void SetOnSelectionRequested(std::function<void()> callback) { onSelectionRequested = MoveTemp(callback); }
    void SetOnActivated(std::function<void()> callback) { onActivated = MoveTemp(callback); }
    void SetOnContextMenuRequested(std::function<void(vec2)> callback) { onContextMenuRequested = MoveTemp(callback); }

  private:
    std::string normalStyle;
    std::string selectedStyle;
    std::function<void()> onSelectionRequested;
    std::function<void()> onActivated;
    std::function<void(vec2)> onContextMenuRequested;
    bool selected = false;
};

}
