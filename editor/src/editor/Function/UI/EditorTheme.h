#pragma once

#include "Function/UI/Theme.h"

namespace Zafkiel
{

class Font;

namespace EditorStyleNames
{
inline constexpr const char *MenuBar = "Editor.MenuBar";
inline constexpr const char *MenuBarButton = "Editor.MenuBar.Button";
inline constexpr const char *MenuBarText = "Editor.MenuBar.Text";
inline constexpr const char *MenuPopup = "Editor.Menu.Popup";
inline constexpr const char *MenuItem = "Editor.Menu.Item";
inline constexpr const char *MenuText = "Editor.Menu.Text";
inline constexpr const char *MenuTextDisabled = "Editor.Menu.Text.Disabled";
inline constexpr const char *DockTabBar = "Editor.Dock.TabBar";
inline constexpr const char *DockPanel = "Editor.Dock.Panel";
inline constexpr const char *DockSplitter = "Editor.Dock.Splitter";
inline constexpr const char *Docking = "Editor.Docking";
inline constexpr const char *DockTabActive = "Editor.Dock.Tab.Active";
inline constexpr const char *DockTabInactive = "Editor.Dock.Tab.Inactive";
inline constexpr const char *DockTabText = "Editor.Dock.Tab.Text";
inline constexpr const char *DockTabClose = "Editor.Dock.Tab.Close";
inline constexpr const char *DockPanelFocused = "Editor.Dock.Panel.Focused";
inline constexpr const char *Workspace = "Editor.Workspace";
inline constexpr const char *StatusBar = "Editor.StatusBar";
inline constexpr const char *Placeholder = "Editor.Placeholder";
inline constexpr const char *PanelText = "Editor.Panel.Text";
inline constexpr const char *AssetRow = "Editor.Asset.Row";
inline constexpr const char *AssetRowSelected = "Editor.Asset.Row.Selected";
inline constexpr const char *ToolbarButton = "Editor.Toolbar.Button";
inline constexpr const char *PlayButton = "Editor.Toolbar.Play";
inline constexpr const char *StopButton = "Editor.Toolbar.Stop";
inline constexpr const char *HierarchyRow = "Editor.Hierarchy.Row";
inline constexpr const char *HierarchyRowSelected = "Editor.Hierarchy.Row.Selected";
inline constexpr const char *HierarchyExpander = "Editor.Hierarchy.Expander";
inline constexpr const char *HierarchyText = "Editor.Hierarchy.Text";
inline constexpr const char *HierarchySearchBox = "Editor.Hierarchy.SearchBox";
inline constexpr const char *SceneViewport = "Editor.SceneViewport";
inline constexpr const char *InspectorHeader = "Editor.Inspector.Header";
inline constexpr const char *InspectorBody = "Editor.Inspector.Body";
inline constexpr const char *InspectorRow = "Editor.Inspector.Row";
inline constexpr const char *InspectorName = "Editor.Inspector.Name";
inline constexpr const char *InspectorValue = "Editor.Inspector.Value";
inline constexpr const char *CheckBox = "Editor.CheckBox";
inline constexpr const char *ComboButton = "Editor.ComboButton";
inline constexpr const char *ComboPopup = "Editor.ComboBox.Popup";
inline constexpr const char *ComboRow = "Editor.ComboBox.Row";
inline constexpr const char *ComboRowSelected = "Editor.ComboBox.Row.Selected";
inline constexpr const char *ComboText = "Editor.ComboBox.Text";
inline constexpr const char *DemoPopupButton = "Editor.Demo.PopupButton";
inline constexpr const char *DemoPopup = "Editor.Demo.Popup";
inline constexpr const char *DemoPopupText = "Editor.Demo.Popup.Text";
}

struct EditorDockingStyle
{
    vec4 previewColor = vec4(1.0f, 1.0f, 1.0f, 0.3f);
};

struct EditorHierarchyStyle
{
    vec4 expanderColor = vec4(0.82f, 0.84f, 0.88f, 1.0f);
};

class EditorTheme
{
  public:
    static Ref<Theme> Create(const Ref<Font> &font);
};

}
