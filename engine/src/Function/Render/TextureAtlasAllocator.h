#pragma once

namespace Zafkiel
{

class ShelfTextureAtlasAllocator
{
  public:
    ShelfTextureAtlasAllocator(uint32 width = 1024, uint32 height = 1024, uint32 padding = 1)
        : width(width), height(height), padding(padding), cursorX(padding), cursorY(padding) {}

    bool Allocate(uint32 allocationWidth, uint32 allocationHeight, ivec2 &position)
    {
        if (allocationWidth + padding * 2 > width || allocationHeight + padding * 2 > height)
            return false;

        if (cursorX + allocationWidth + padding > width)
        {
            cursorX = padding;
            cursorY += rowHeight + padding;
            rowHeight = 0;
        }
        if (cursorY + allocationHeight + padding > height)
            return false;

        position = ivec2(cursorX, cursorY);
        cursorX += allocationWidth + padding;
        rowHeight = std::max(rowHeight, allocationHeight);
        return true;
    }

  private:
    uint32 width;
    uint32 height;
    uint32 padding;
    uint32 cursorX;
    uint32 cursorY;
    uint32 rowHeight = 0;
};

}
