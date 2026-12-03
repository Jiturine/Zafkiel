#include "Function/UI/PopupLayer.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/WidgetGeometryList.h"

namespace Zafkiel
{

uint32 PopupRoot::GenerateDrawElements(WidgetGeometry allocatedGeometry,
                                       DrawElementList &drawElementList,
                                       WidgetGeometryList &widgetGeometryList,
                                       uint32 layerId)
{
    widgetGeometryList.AddWidgetGeometry(
        this, allocatedGeometry, drawElementList.GetCurrentClipState().rect, layerId);
    return CompoundWidget::GenerateDrawElements(
        allocatedGeometry, drawElementList, widgetGeometryList, layerId);
}

void PopupLayer::AddEntry(Entry entry)
{
    entries.push_back(MoveTemp(entry));
}

void PopupLayer::RemoveEntriesFrom(size_t index)
{
    if (index < entries.size())
        entries.erase(entries.begin() + index, entries.end());
}

void PopupLayer::ClearEntries()
{
    entries.clear();
}

bool PopupLayer::ContainsRoot(const Ref<Widget> &widget) const
{
    return std::ranges::any_of(entries, [&widget](const Entry &entry) {
        return entry.root == widget;
    });
}

uint32 PopupLayer::GenerateDrawElements(WidgetGeometry allocatedGeometry,
                                        DrawElementList &drawElementList,
                                        WidgetGeometryList &widgetGeometryList,
                                        uint32 layerId)
{
    uint32 maxLayerId = layerId;
    for (const Entry &entry : entries)
    {
        if (!entry.root)
            continue;

        const WidgetGeometry popupGeometry = CalculatePopupGeometry(
            allocatedGeometry, entry.anchorGeometry, entry.root->GetDesiredSize(), entry.placement);
        maxLayerId = entry.root->Draw(
            popupGeometry, drawElementList, widgetGeometryList, this, maxLayerId + 1);
    }
    return maxLayerId;
}

WidgetGeometry PopupLayer::CalculatePopupGeometry(WidgetGeometry windowGeometry,
                                                  WidgetGeometry anchorGeometry,
                                                  vec2 desiredSize,
                                                  PopupPlacement placement)
{
    const vec2 windowMinimum = windowGeometry.position;
    const vec2 nonNegativeWindowSize{
        std::max(0.0f, windowGeometry.size.x),
        std::max(0.0f, windowGeometry.size.y),
    };
    const vec2 windowMaximum = windowGeometry.position + nonNegativeWindowSize;
    vec2 size{
        std::clamp(desiredSize.x, 0.0f, nonNegativeWindowSize.x),
        std::clamp(desiredSize.y, 0.0f, nonNegativeWindowSize.y),
    };

    vec2 position = anchorGeometry.position;
    switch (placement)
    {
    case PopupPlacement::BelowAnchor:
    {
        const float below = std::max(0.0f, windowMaximum.y - (anchorGeometry.position.y + anchorGeometry.size.y));
        const float above = std::max(0.0f, anchorGeometry.position.y - windowMinimum.y);
        if (size.y <= below || below >= above)
        {
            size.y = std::min(size.y, below);
            position.y = anchorGeometry.position.y + anchorGeometry.size.y;
        }
        else
        {
            size.y = std::min(size.y, above);
            position.y = anchorGeometry.position.y - size.y;
        }
        break;
    }
    case PopupPlacement::AboveAnchor:
    {
        const float above = std::max(0.0f, anchorGeometry.position.y - windowMinimum.y);
        const float below = std::max(0.0f, windowMaximum.y - (anchorGeometry.position.y + anchorGeometry.size.y));
        if (size.y <= above || above >= below)
        {
            size.y = std::min(size.y, above);
            position.y = anchorGeometry.position.y - size.y;
        }
        else
        {
            size.y = std::min(size.y, below);
            position.y = anchorGeometry.position.y + anchorGeometry.size.y;
        }
        break;
    }
    case PopupPlacement::RightOfAnchor:
    {
        const float right = std::max(0.0f, windowMaximum.x - (anchorGeometry.position.x + anchorGeometry.size.x));
        const float left = std::max(0.0f, anchorGeometry.position.x - windowMinimum.x);
        if (size.x <= right || right >= left)
        {
            size.x = std::min(size.x, right);
            position.x = anchorGeometry.position.x + anchorGeometry.size.x;
        }
        else
        {
            size.x = std::min(size.x, left);
            position.x = anchorGeometry.position.x - size.x;
        }
        break;
    }
    case PopupPlacement::LeftOfAnchor:
    {
        const float left = std::max(0.0f, anchorGeometry.position.x - windowMinimum.x);
        const float right = std::max(0.0f, windowMaximum.x - (anchorGeometry.position.x + anchorGeometry.size.x));
        if (size.x <= left || left >= right)
        {
            size.x = std::min(size.x, left);
            position.x = anchorGeometry.position.x - size.x;
        }
        else
        {
            size.x = std::min(size.x, right);
            position.x = anchorGeometry.position.x + anchorGeometry.size.x;
        }
        break;
    }
    case PopupPlacement::AtPosition:
        break;
    }

    position.x = std::clamp(position.x, windowMinimum.x, std::max(windowMinimum.x, windowMaximum.x - size.x));
    position.y = std::clamp(position.y, windowMinimum.y, std::max(windowMinimum.y, windowMaximum.y - size.y));
    return {.size = size, .position = position};
}

}
