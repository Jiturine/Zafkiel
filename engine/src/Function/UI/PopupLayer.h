#pragma once

#include "Function/UI/CompoundWidget.h"
#include "Function/UI/Popup.h"

namespace Zafkiel
{

class PopupRoot : public CompoundWidget
{
  public:
    void Construct(const Ref<Widget> &popupContent)
    {
        SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[popupContent]);
        clipping = WidgetClipping::ClipToBounds;
    }

    uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry,
                                DrawElementList &drawElementList,
                                WidgetGeometryList &widgetGeometryList,
                                uint32 layerId) override;
};

class PopupLayer : public Widget
{
  public:
    struct Entry
    {
        uint64 id = 0;
        Ref<PopupRoot> root;
        WidgetGeometry anchorGeometry{};
        PopupPlacement placement = PopupPlacement::BelowAnchor;
    };

    void Construct() {}

    vec2 GetDesiredSize() const override { return vec2(0.0f); }

    uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry,
                                DrawElementList &drawElementList,
                                WidgetGeometryList &widgetGeometryList,
                                uint32 layerId) override;

    void AddEntry(Entry entry);
    void RemoveEntriesFrom(size_t index);
    void ClearEntries();

    const std::vector<Entry> &GetEntries() const { return entries; }

    bool ContainsRoot(const Ref<Widget> &widget) const;

    static WidgetGeometry CalculatePopupGeometry(WidgetGeometry windowGeometry,
                                                 WidgetGeometry anchorGeometry,
                                                 vec2 desiredSize,
                                                 PopupPlacement placement);

  private:
    std::vector<Entry> entries;
};

}
