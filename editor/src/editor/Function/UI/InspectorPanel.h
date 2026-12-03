#pragma once

#include "Core/Base/UUID.h"
#include "Function/UI/CompoundWidget.h"
#include "Function/UI/Panel.h"
#include "Function/UI/ScrollView.h"
#include "Function/UI/StyledText.h"

namespace Zafkiel
{
class World;

struct InspectorProperty
{
    std::string name, value;
    bool operator==(const InspectorProperty &) const = default;
};

struct InspectorSection
{
    std::string name;
    std::vector<InspectorProperty> properties;
    bool operator==(const InspectorSection &) const = default;
};

class InspectorPanel : public CompoundWidget
{
  public:
    void Construct();
    void SetSelection(UUID uuid);
    UUID GetSelection() const { return selected; }
    // 仅主线程调用；立即读取为字符串快照，不保存 World、组件或脚本实例指针。
    void Update(World *world);
    const std::vector<InspectorSection> &GetSections() const { return sections; }

  private:
    void Rebuild();
    UUID selected{0};
    Ref<StyledText> title, identity;
    Ref<Panel> properties;
    Ref<ScrollView> scroll;
    std::vector<InspectorSection> sections;
    std::vector<Ref<StyledText>> values;
    std::unordered_map<std::string, bool> expansion;
    bool selectionChanged = true;
};
}
