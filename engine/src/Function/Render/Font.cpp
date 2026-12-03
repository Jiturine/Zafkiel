#include "Function/Render/Font.h"
#include "Function/RHI/RHI.h"

#include <msdf-atlas-gen/msdf-atlas-gen.h>
#include <msdfgen.h>
#include <msdfgen/ext/import-font.h>
#include <unicode/utf8.h>
#include <span>

namespace Zafkiel
{

Font::Font(const Path &path)
    : path(path)
{
    std::vector<char32> ascii;
    ascii.reserve(msdf_atlas::Charset::ASCII.size());
    for (auto codepoint : msdf_atlas::Charset::ASCII)
        ascii.push_back(static_cast<char32>(codepoint));
    AddGlyphs(ascii);
}

bool Font::EnsureGlyphs(std::string_view text)
{
    std::vector<char32> missing;
    int32 index = 0;
    while (index < static_cast<int32>(text.size()))
    {
        UChar32 codepoint;
        U8_NEXT(text.data(), index, static_cast<int32>(text.size()), codepoint);
        if (codepoint < 0)
            break;
        const char32 character = static_cast<char32>(codepoint);
        if (!requestedCodepoints.contains(character) && !unavailableCodepoints.contains(character) &&
            std::ranges::find(missing, character) == missing.end())
        {
            missing.push_back(character);
        }
    }
    return !missing.empty() && AddGlyphs(missing);
}

bool Font::SupportsCharacter(const Path &path, char32 codepoint)
{
    msdfgen::FreetypeHandle *library = msdfgen::initializeFreetype();
    if (!library)
        return false;
    msdfgen::FontHandle *font = msdfgen::loadFont(library, path.string().c_str());
    if (!font)
    {
        msdfgen::deinitializeFreetype(library);
        return false;
    }
    msdfgen::GlyphIndex glyphIndex;
    const bool supported = msdfgen::getGlyphIndex(glyphIndex, font, static_cast<msdfgen::unicode_t>(codepoint));
    msdfgen::destroyFont(font);
    msdfgen::deinitializeFreetype(library);
    return supported;
}

bool Font::AddGlyphs(const std::vector<char32> &codepoints)
{
    msdfgen::FreetypeHandle *library = msdfgen::initializeFreetype();
    if (!library)
        return false;
    msdfgen::FontHandle *font = msdfgen::loadFont(library, path.string().c_str());
    if (!font)
    {
        msdfgen::deinitializeFreetype(library);
        return false;
    }

    std::vector<char32> supported;
    for (char32 codepoint : codepoints)
    {
        msdfgen::GlyphIndex glyphIndex;
        if (msdfgen::getGlyphIndex(glyphIndex, font, static_cast<msdfgen::unicode_t>(codepoint)))
            supported.push_back(codepoint);
        else
            unavailableCodepoints.insert(codepoint);
    }

    bool addedAny = false;
    std::function<bool(std::span<const char32>)> generateBatch;
    generateBatch = [&](std::span<const char32> batch) -> bool {
        if (batch.empty())
            return true;

        msdf_atlas::Charset charset;
        for (char32 codepoint : batch)
            charset.add(static_cast<msdf_atlas::unicode_t>(codepoint));

        std::vector<msdf_atlas::GlyphGeometry> glyphs;
        msdf_atlas::FontGeometry geometry(&glyphs);
        geometry.loadCharset(font, 1.0, charset);

        msdf_atlas::TightAtlasPacker packer;
        packer.setPixelRange(pixelRange);
        packer.setMiterLimit(1.0);
        packer.setScale(40.0);
        if (packer.pack(glyphs.data(), glyphs.size()) != 0)
            return false;

        int width = 0;
        int height = 0;
        packer.getDimensions(width, height);
        if ((width > static_cast<int>(atlasPageSize - 2) || height > static_cast<int>(atlasPageSize - 2)) && batch.size() > 1)
        {
            const size_t middle = batch.size() / 2;
            return generateBatch(batch.first(middle)) && generateBatch(batch.subspan(middle));
        }
        if (width > static_cast<int>(atlasPageSize - 2) || height > static_cast<int>(atlasPageSize - 2))
            return false;

        const auto &metrics = geometry.getMetrics();
        lineHeight = metrics.ascenderY - metrics.descenderY;
        ascender = metrics.ascenderY;
        descender = metrics.descenderY;
        const float fontScale = 1.0f / lineHeight;

        uint32 pageIndex = 0;
        ivec2 pageOffset(0);
        if (width > 0 && height > 0)
        {
            std::tie(pageIndex, pageOffset) = AllocateAtlasRegion(width, height);

            msdf_atlas::GeneratorAttributes attributes;
            attributes.config.overlapSupport = true;
            attributes.scanlinePass = true;
            for (auto &glyph : glyphs)
                glyph.edgeColoring(msdfgen::edgeColoringInkTrap, 3.0, 0);

            msdf_atlas::ImmediateAtlasGenerator<float, 3, msdf_atlas::msdfGenerator, msdf_atlas::BitmapAtlasStorage<float, 3>> generator(width, height);
            generator.setAttributes(attributes);
            generator.setThreadCount(8);
            generator.generate(glyphs.data(), glyphs.size());
            const msdfgen::BitmapConstRef<float, 3> bitmap(generator.atlasStorage());

            std::vector<uint8> rgbaData;
            rgbaData.reserve(width * height * 4);
            for (int y = height - 1; y >= 0; --y)
            {
                uint32 sourceIndex = y * width * 3;
                for (int x = 0; x < width; ++x)
                {
                    rgbaData.push_back(static_cast<uint8>(std::clamp(bitmap.pixels[sourceIndex++], 0.0f, 1.0f) * 255.0f));
                    rgbaData.push_back(static_cast<uint8>(std::clamp(bitmap.pixels[sourceIndex++], 0.0f, 1.0f) * 255.0f));
                    rgbaData.push_back(static_cast<uint8>(std::clamp(bitmap.pixels[sourceIndex++], 0.0f, 1.0f) * 255.0f));
                    rgbaData.push_back(0);
                }
            }
            GlobalRHICmdList->UpdateTexture2D(
                atlasPages[pageIndex].texture.get(),
                {static_cast<uint32>(pageOffset.x), static_cast<uint32>(pageOffset.y), static_cast<uint32>(width), static_cast<uint32>(height)},
                Buffer(rgbaData.data(), static_cast<uint32>(rgbaData.size())));
        }
        else if (atlasPages.empty())
        {
            pageIndex = CreateAtlasPage();
        }

        for (auto &glyph : glyphs)
        {
            double al, ab, ar, at;
            glyph.getQuadAtlasBounds(al, ab, ar, at);
            double pl, pb, pr, pt;
            glyph.getQuadPlaneBounds(pl, pb, pr, pt);

            vec2 atlasMin(
                (pageOffset.x + al) / atlasPageSize,
                (pageOffset.y + height - ab) / atlasPageSize);
            vec2 atlasMax(
                (pageOffset.x + ar) / atlasPageSize,
                (pageOffset.y + height - at) / atlasPageSize);
            vec2 planeMin(pl, pb), planeMax(pr, pt);
            planeMin *= fontScale;
            planeMax *= fontScale;

            glyphDatas[glyph.getCodepoint()] = {
                .codepoint = glyph.getCodepoint(),
                .advance = static_cast<float>(glyph.getAdvance() * fontScale),
                .atlasCoordMin = atlasMin,
                .atlasCoordMax = atlasMax,
                .planeCoordMin = planeMin,
                .planeCoordMax = planeMax,
                .altasIndex = pageIndex,
            };
            requestedCodepoints.insert(glyph.getCodepoint());
            addedAny = true;
        }
        for (const auto &[characters, kerning] : geometry.getKerning())
            kernings[characters] = kerning * fontScale;
        return true;
    };

    const bool succeeded = generateBatch(supported);
    if (succeeded && !supported.empty())
    {
        msdfgen::FontMetrics metrics;
        if (msdfgen::getFontMetrics(metrics, font, msdfgen::FONT_SCALING_NONE))
        {
            const float fontScale = 1.0f / static_cast<float>(metrics.ascenderY - metrics.descenderY);
            std::set<char32> allCodepoints = requestedCodepoints;
            allCodepoints.insert(supported.begin(), supported.end());
            for (char32 added : supported)
            {
                for (char32 existing : allCodepoints)
                {
                    double kerning = 0.0;
                    if (msdfgen::getKerning(kerning, font, static_cast<msdfgen::unicode_t>(added), static_cast<msdfgen::unicode_t>(existing), msdfgen::FONT_SCALING_NONE) && kerning != 0.0)
                        kernings[{added, existing}] = static_cast<float>(kerning) * fontScale;
                    if (msdfgen::getKerning(kerning, font, static_cast<msdfgen::unicode_t>(existing), static_cast<msdfgen::unicode_t>(added), msdfgen::FONT_SCALING_NONE) && kerning != 0.0)
                        kernings[{existing, added}] = static_cast<float>(kerning) * fontScale;
                }
            }
        }
    }
    msdfgen::destroyFont(font);
    msdfgen::deinitializeFreetype(library);
    if (addedAny)
        ++revision;
    return succeeded && addedAny;
}

std::pair<uint32, ivec2> Font::AllocateAtlasRegion(uint32 width, uint32 height)
{
    for (uint32 pageIndex = 0; pageIndex < atlasPages.size(); ++pageIndex)
    {
        auto &page = atlasPages[pageIndex];
        ivec2 result;
        if (page.allocator.Allocate(width, height, result))
            return {pageIndex, result};
    }

    const uint32 pageIndex = CreateAtlasPage();
    auto &page = atlasPages[pageIndex];
    ivec2 result;
    if (!page.allocator.Allocate(width, height, result))
        Log::Fatal("A glyph is larger than an empty font atlas page");
    return {pageIndex, result};
}

uint32 Font::CreateAtlasPage()
{
    std::vector<uint8> emptyPixels(atlasPageSize * atlasPageSize * 4, 0);
    RHITextureDesc desc{
        .width = atlasPageSize,
        .height = atlasPageSize,
        .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload,
        .initialState = RHITextureState::ShaderReadGraphics(),
        .wrap = TextureWrap::Clamp,
        .filter = TextureFilter::Linear,
    };
    AtlasPage page;
    page.texture = GlobalRHICmdList->CreateTexture(desc, Buffer(emptyPixels.data(), static_cast<uint32>(emptyPixels.size())));
    atlasPages.push_back(MoveTemp(page));
    return static_cast<uint32>(atlasPages.size() - 1);
}

const GlyphData *Font::GetGlyphData(char32 ch) const
{
    auto iterator = glyphDatas.find(ch);
    return iterator != glyphDatas.end() ? &iterator->second : nullptr;
}

float Font::GetKerning(char32 ch, char32 next) const
{
    auto iterator = kernings.find({ch, next});
    return iterator != kernings.end() ? iterator->second : 0.0f;
}

}
