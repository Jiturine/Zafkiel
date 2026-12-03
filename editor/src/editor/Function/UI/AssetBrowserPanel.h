#pragma once

#include "Function/UI/ListView.h"
#include "Function/UI/StyledText.h"
#include "Function/UI/StyledButton.h"
#include "Resource/Asset.h"
#include "Resource/MaterialAsset.h"
#include "Function/UI/Popup.h"
#include "Platform/Filesystem/Filesystem.h"

namespace Zafkiel
{
class StyledText;
class StyledButton;

struct AssetBrowserEntry
{
    Path path;
    std::string name;
    bool directory = false;
    AssetHandle handle{0};
    bool operator==(const AssetBrowserEntry &) const = default;
};

class AssetBrowserPanel : public CompoundWidget
{
  public:
    using Dispatcher = std::function<void(std::function<void()>)>;
    void Construct(Path root, std::function<void(AssetHandle)> openScene = {}, Dispatcher dispatch = {},
                   std::function<void(Path, ShaderFamily)> importModel = {}, std::function<void(AssetHandle)> setStartScene = {},
                   std::function<void(Path)> createScene = {});
    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &draw, WidgetGeometryList &widgets, uint32 layer) override;
    Reply OnMouseButtonDown(WidgetGeometry geometry, PointerEvent &event) override;
    Ref<Widget> BuildContextMenu(std::optional<AssetBrowserEntry> entry = {});
    bool Navigate(const Path &relativePath);
    void GoUp();
    void Refresh();
    void Activate(const AssetBrowserEntry &entry);
    const Path &GetDirectory() const { return directory; }
    Ref<ListView<AssetBrowserEntry>> GetList() const { return list; }

  private:
    Path root, directory;
    Ref<ListView<AssetBrowserEntry>> list;
    Ref<StyledText> pathText;
    Ref<StyledButton> upButton;
    std::function<void(AssetHandle)> openScene;
    Dispatcher dispatch;
    std::function<void(Path, ShaderFamily)> importModel;
    std::function<void(AssetHandle)> setStartScene;
    std::function<void(Path)> createScene;
    PopupHandle contextMenu;
    void ShowContextMenu(vec2 position, std::optional<AssetBrowserEntry> entry = {});
};
}
