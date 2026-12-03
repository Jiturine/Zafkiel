#include "editor/Function/UI/Docking/DockSubWindow.h"
#include "editor/Function/UI/Docking/DockSpace.h"

namespace Zafkiel
{

Ref<DockSpace> DockSubWindow::GetParentDockSpace()
{
    return parentDockSpace.Lock();
}

Reply DockSubWindow::OnPreviewMouseButtonDown(WidgetGeometry, PointerEvent &)
{
    if (auto dockSpace = parentDockSpace.Lock()) dockSpace->RaiseSubWindow(this);
    return Reply::Unhandled();
}

}
