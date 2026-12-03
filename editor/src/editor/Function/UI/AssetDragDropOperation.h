#pragma once

#include "Function/UI/InputEvent.h"
#include "Resource/Asset.h"
#include "Platform/Filesystem/Filesystem.h"

namespace Zafkiel
{
// 只传资产身份，不携带控件、World 或实体指针；根目录用于拒绝其他项目的旧拖放。
class AssetDragDropOperation : public DragDropOperation
{
  public:
    AssetDragDropOperation(AssetHandle handle, Path root) : handle(handle), root(MoveTemp(root)) {}

    AssetHandle GetHandle() const { return handle; }
    const Path &GetAssetRoot() const { return root; }

  private:
    AssetHandle handle;
    Path root;
};
}
