#pragma once
#include "Function/UI/SubWindow.h"

namespace Zafkiel
{

class DockSpace;

class DockSubWindow : public SubWindow
{
  public:
    void SetParentDockSpace(const Ref<DockSpace> &parent)
    {
        parentDockSpace = parent;
    }

    Ref<DockSpace> GetParentDockSpace();
    Reply OnPreviewMouseButtonDown(WidgetGeometry geometry, PointerEvent &event) override;

  private:
    WeakRef<DockSpace> parentDockSpace;
};

}
