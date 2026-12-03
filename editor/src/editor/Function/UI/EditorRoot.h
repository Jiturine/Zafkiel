#pragma once
#include "Function/UI/CompoundWidget.h"
#include "editor/Function/UI/EditorPanel.h"
#include "editor/Function/UI/Docking/DockSpace.h"
#include "editor/Function/UI/Docking/DockTab.h"
#include "Function/UI/StyledText.h"

namespace Zafkiel
{
class DockSpace;
class DockTab;
class DockTabStack;
class StyledText;

struct EditorRootArgs
{
    std::function<void()> openProject, closeProject, saveScene, exportProject, exit;
    std::function<bool()> canSave;
    std::function<bool()> canExport;
    std::function<Ref<Widget>(EditorPanelType, EditorPanelID)> createPanel;
    std::function<void(EditorPanelType, const Ref<Widget> &)> panelClosing;
    std::function<void()> lastGameViewClosed;
};

struct EditorPanelInstance
{
    EditorPanelID id;
    EditorPanelType type;
    Ref<Widget> widget;
    Ref<DockTab> tab;
};

// 只管理控件实例，不拥有 World 或游戏运行状态。
class EditorRoot : public CompoundWidget
{
  public:
    void Construct(EditorRootArgs args);
    EditorPanelID OpenPanel(EditorPanelType type);
    void ClosePanel(EditorPanelID id);
    void CloseAllPanels();
    void SetProjectOpen(bool open);
    void SetStatus(const std::string &text);
    void Queue(std::function<void()> command) { commands.push_back(MoveTemp(command)); }
    void ProcessCommands();
    Ref<Widget> GetPanel(EditorPanelID id) const;
    const std::vector<EditorPanelInstance> &GetPanels() const { return panels; }
    Ref<DockSpace> GetDockSpace() const { return dockSpace; }

  private:
    Ref<DockTabStack> CreatePanelStack(EditorPanelType type);
    void CreateDefaultLayout();
    EditorRootArgs args;
    Ref<DockSpace> dockSpace;
    Ref<StyledText> statusText;
    std::vector<EditorPanelInstance> panels;
    std::vector<std::function<void()>> commands;
    EditorPanelID nextID = 0;
    bool projectOpen = false;
};
}
