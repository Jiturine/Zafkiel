#include "editor/Function/UI/Docking/DockNode.h"
#include "editor/Function/UI/Docking/DockSplitter.h"
#include "editor/Function/UI/Docking/DockSpace.h"

namespace Zafkiel
{

Ref<DockSpace> DockNode::GetDockSpace()
{
    return parent.IsValid() ? parent.Lock()->GetDockSpace() : nullptr;
}

}