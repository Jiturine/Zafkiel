#pragma once

namespace Zafkiel
{

enum class WidgetClipping : uint8
{
    Inherit,
    ClipToBounds,
    OnDemand,
};

struct ClipRect
{
    vec2 minimum = vec2(0.0f);
    vec2 maximum = vec2(0.0f);

    static ClipRect FromGeometry(vec2 position, vec2 size)
    {
        return {position, position + size};
    }

    static ClipRect Intersect(const ClipRect &a, const ClipRect &b)
    {
        ClipRect result{
            vec2(std::max(a.minimum.x, b.minimum.x), std::max(a.minimum.y, b.minimum.y)),
            vec2(std::min(a.maximum.x, b.maximum.x), std::min(a.maximum.y, b.maximum.y))
        };
        if (result.IsEmpty())
        {
            result.maximum = result.minimum;
        }
        return result;
    }

    bool IsEmpty() const
    {
        return maximum.x <= minimum.x || maximum.y <= minimum.y;
    }

    bool Contains(vec2 point) const
    {
        return point.x >= minimum.x && point.x < maximum.x &&
               point.y >= minimum.y && point.y < maximum.y;
    }

    bool operator==(const ClipRect &) const = default;
};

using ClipStateId = uint32;

struct ClipState
{
    ClipRect rect;
};

class ClipManager
{
  public:
    void Reset(const ClipRect &rootClip)
    {
        clipStates.clear();
        clipStack.clear();
        clipStates.push_back({rootClip});
        clipStack.push_back(0);
    }

    ClipStateId PushClip(const ClipRect &clipRect)
    {
        assert(!clipStack.empty());
        const ClipRect effectiveClip = ClipRect::Intersect(GetCurrentClipState().rect, clipRect);

        for (ClipStateId id = 0; id < clipStates.size(); ++id)
        {
            if (clipStates[id].rect == effectiveClip)
            {
                clipStack.push_back(id);
                return id;
            }
        }

        const ClipStateId id = static_cast<ClipStateId>(clipStates.size());
        clipStates.push_back({effectiveClip});
        clipStack.push_back(id);
        return id;
    }

    void PopClip()
    {
        assert(clipStack.size() > 1 && "The root clipping state cannot be popped");
        clipStack.pop_back();
    }

    ClipStateId GetCurrentClipStateId() const
    {
        assert(!clipStack.empty());
        return clipStack.back();
    }

    const ClipState &GetCurrentClipState() const
    {
        return GetClipState(GetCurrentClipStateId());
    }

    const ClipState &GetClipState(ClipStateId id) const
    {
        assert(id < clipStates.size());
        return clipStates[id];
    }

    bool IsCurrentClipEmpty() const
    {
        return GetCurrentClipState().rect.IsEmpty();
    }

  private:
    std::vector<ClipState> clipStates;
    std::vector<ClipStateId> clipStack;
};

} // namespace Zafkiel
