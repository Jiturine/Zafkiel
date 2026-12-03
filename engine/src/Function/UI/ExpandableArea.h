#pragma once

#include "Function/UI/Panel.h"
#include "Function/UI/StyledButton.h"

namespace Zafkiel
{
// 通用的“标题＋折叠内容”容器，不依赖组件、反射或编辑器选择状态。
class ExpandableArea : public CompoundWidget
{
  public:
    void Construct(Ref<Widget> header, Ref<Widget> body, bool expanded = true,
                   std::string headerStyle = "Button");
    bool IsExpanded() const { return expanded; }
    void SetExpanded(bool value);
    void SetBody(Ref<Widget> body);
    void SetOnExpansionChanged(std::function<void(bool)> action) { onExpansionChanged = MoveTemp(action); }
    Ref<StyledButton> GetHeaderButton() const { return headerButton; }
    Reply OnKeyDown(WidgetGeometry geometry, KeyEvent &event) override;

  private:
    Ref<Panel> layout;
    Ref<StyledButton> headerButton;
    Ref<Widget> body, arrow;
    std::function<void(bool)> onExpansionChanged;
    bool expanded = true;
};
}
