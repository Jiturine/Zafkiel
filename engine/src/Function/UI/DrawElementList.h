#pragma once
#include "Function/RHI/RHIResources.h"
#include "Function/Render/Font.h"
#include "Function/UI/Clipping.h"

namespace Zafkiel
{

class DrawElementList
{
  public:
    void Clear()
    {
        elements.clear();
        batches.clear();
    }

    void ResetClipping(const ClipRect &rootClip) { clipManager.Reset(rootClip); }

    ClipStateId PushClip(const ClipRect &clipRect) { return clipManager.PushClip(clipRect); }

    void PopClip() { clipManager.PopClip(); }

    const ClipState &GetCurrentClipState() const { return clipManager.GetCurrentClipState(); }

    const ClipState &GetClipState(ClipStateId id) const { return clipManager.GetClipState(id); }

    void AddQuad(uint32 layerId, vec2 quadPosMin, vec2 quadPosMax, vec4 color, RHITexture *texture = nullptr,
                 const Ref<RHITexture> *textureSource = nullptr, bool flipTextureY = false,
                 float rotation = 0.0f)
    {
        if (!clipManager.IsCurrentClipEmpty())
            elements.push_back(CreateScope<QuadElement>(
                layerId, clipManager.GetCurrentClipStateId(), quadPosMin, quadPosMax, color, texture,
                textureSource, flipTextureY, rotation));
    }

    void AddText(uint32 layerId, const std::string &str, Font *font, float fontSize, vec2 pos, vec3 color)
    {
        if (!clipManager.IsCurrentClipEmpty())
            elements.push_back(CreateScope<TextElement>(layerId, clipManager.GetCurrentClipStateId(), str, font, fontSize, pos, color));
    }

    enum DrawElementType
    {
        Quad, 
        Text,
    };
    
    struct DrawElement
    {
        DrawElement(DrawElementType type, uint32 layerId, ClipStateId clipStateId)
            : type(type), layerId(layerId), clipStateId(clipStateId) {}

        DrawElementType type;

        uint32 layerId;

        ClipStateId clipStateId;
    };

    struct QuadElement : public DrawElement
    {
        QuadElement(uint32 layerId, ClipStateId clipStateId, vec2 quadPosMin, vec2 quadPosMax, vec4 color,
                    RHITexture *texture, const Ref<RHITexture> *textureSource, bool flipTextureY,
                    float rotation)
            : DrawElement(DrawElementType::Quad, layerId, clipStateId), quadPosMin(quadPosMin), quadPosMax(quadPosMax),
              color(color), texture(texture), textureSource(textureSource), flipTextureY(flipTextureY),
              rotation(rotation) {}

        [[nodiscard]] RHITexture *ResolveTexture() const
        {
            return textureSource ? textureSource->get() : texture;
        }

        vec2 quadPosMin;
        vec2 quadPosMax;
        vec4 color;
        RHITexture *texture;
        // Widget-backed images can change their RG texture after UI layout was
        // prepared but before the UI pass executes. Resolve that reference lazily.
        const Ref<RHITexture> *textureSource;
        bool flipTextureY = false;
        float rotation = 0.0f;
    };

    struct TextElement : public DrawElement
    {
        TextElement(uint32 layerId, ClipStateId clipStateId, const std::string &str, Font *font, float fontSize, vec2 pos, vec3 color)
            : DrawElement(DrawElementType::Text, layerId, clipStateId), str(str), font(font), fontSize(fontSize), pos(pos), color(color) {}

        std::string str;
        Font *font;
        float fontSize;
        vec2 pos;
        vec3 color;
    };
    
    struct ElementBatch
    {
        uint32 layerId;
        DrawElementType type;
        ClipStateId clipStateId;
        std::vector<Scope<DrawElement>> elements;
    };

  private:
    std::vector<Scope<DrawElement>> elements;

    std::vector<ElementBatch> batches;

    ClipManager clipManager;

  public:
    void GenerateBatches();

    const std::vector<ElementBatch> &GetBatches() const { return batches; }

};

}
