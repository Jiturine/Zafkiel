#pragma once
#include "Function/RHI/RHIResources.h"
#include "Platform/Filesystem/Filesystem.h"
#include "Resource/FontAsset.h"
#include "Function/Render/TextureAtlasAllocator.h"

namespace Zafkiel 
{

class Font : public RefCounted
{
  public:
    Font(const Path &path);

    RHITexture *GetFontAtlasTexture(uint32 index) { return index < atlasPages.size() ? atlasPages[index].texture.get() : nullptr; }

    bool EnsureGlyphs(std::string_view text);

    static bool SupportsCharacter(const Path &path, char32 codepoint);

    const GlyphData *GetGlyphData(char32 ch) const;

    float GetKerning(char32 ch, char32 next) const;

    uint32 GetLineHeight() const { return lineHeight; }

    float GetPixelRange() const { return pixelRange; }

    float GetAscender() const { return ascender; }
    float GetDescender() const { return descender; }

    uint64 GetRevision() const { return revision; }

  private:
    bool AddGlyphs(const std::vector<char32> &codepoints);

    struct AtlasPage
    {
        Ref<RHITexture> texture;
        ShelfTextureAtlasAllocator allocator;
    };

    std::pair<uint32, ivec2> AllocateAtlasRegion(uint32 width, uint32 height);

    uint32 CreateAtlasPage();

    static constexpr uint32 atlasPageSize = 1024;

    Path path;

    std::vector<AtlasPage> atlasPages;

    std::unordered_map<char32, GlyphData> glyphDatas;

    std::map<std::pair<char32, char32>, float> kernings;

    float pixelRange = 2.0f;

    float lineHeight;

    float ascender = 0.0f;
    float descender = 0.0f;

    std::set<char32> requestedCodepoints;

    std::set<char32> unavailableCodepoints;

    uint64 revision = 0;
};

}
