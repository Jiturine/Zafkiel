#pragma once
#include "Function/RHI/RHIResources.h"
#include "Function/RHI/SubmissionBufferPool.h"
#include "Function/Render/Font.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/Window.h"

namespace Zafkiel
{

class DrawElementPipeline
{
  public:
    virtual void StartBatch() = 0;

    void EndBatch() { Flush(); }

  protected:
    virtual void Flush() = 0;

    void FlushAndReset()
    {
        Flush();
        StartBatch();
    }
};

class QuadPipeline : public DrawElementPipeline
{
  public:
    explicit QuadPipeline(ImageFormat renderTargetFormat);

    ~QuadPipeline();

    struct QuadProps
    {
        vec3 position = vec3(0.0f);
        vec2 size = vec2(1.0f);
        vec4 color = vec4(1.0f);
        mat4 transform = mat4(1.0f);
        RHITexture *texture = nullptr;
        bool flipTextureY = false;
        float rotation = 0.0f;
        float tilingFactor = 1.0f;
    };
    virtual void Flush() override;

    virtual void StartBatch() override;

    void DrawQuad(const QuadProps &props);

    void OnSubmitted(RHISubmissionId submission);
    
    // 批处理绘制矩形
    struct QuadVertex
    {
        vec3 position;
        vec4 color;
        vec2 texCoord;
        int texIndex;
        uint32 entityID;
    };

    Scope<SubmissionBufferPool> quadVertexBufferPool;

    Ref<RHIBuffer> quadIndexBuffer;
  
    Ref<RHIVertexShader> quadVertexShader;
    Ref<RHIFragmentShader> quadFragmentShader;

    Ref<RHITexture> whiteTexture;
    Ref<RHIGraphicsPipeline> pipeline;

    static constexpr uint32 maxQuads = 10000;
    static constexpr uint32 maxVertices = maxQuads * 4;
    static constexpr uint32 maxIndices = maxQuads * 6;
    static constexpr uint32 maxTextureSlots = 16;

    Ref<RHITexture> textureSlots[maxTextureSlots];
    uint32 textureSlotIndex = 1;
    QuadVertex *quadVertexBufferBase = nullptr;
    QuadVertex *quadVertexBufferPtr = nullptr;
    uint32 quadIndexCount = 0;
    static constexpr vec4 quadVertexPositions[]
    {
        {-0.5f, -0.5f, 0.0f, 1.0f},
        {0.5f, -0.5f, 0.0f, 1.0f},
        {0.5f, 0.5f, 0.0f, 1.0f},
        {-0.5f, 0.5f, 0.0f, 1.0f},
    };
    static constexpr vec2 quadTexCoords[]
    {
        {0.0f, 0.0f},
        {1.0f, 0.0f},
        {1.0f, 1.0f},
        {0.0f, 1.0f},
    };
};
class TextPipeline : public DrawElementPipeline
{
  public:
    explicit TextPipeline(ImageFormat renderTargetFormat);
    ~TextPipeline();
    void DrawString(const std::string &str, Ref<Font> font, float fontSize, const vec2 &pos, const vec3 &color);
    virtual void Flush();
    virtual void StartBatch();

    void OnSubmitted(RHISubmissionId submission);

  private:
    struct TextVertex
    {
        vec3 position;
        vec4 color;
        vec2 texCoord;
        int texIndex;
        uint32 entityID;
    };
    Scope<SubmissionBufferPool> textVertexBufferPool;
    Ref<RHIBuffer> textIndexBuffer;

    Scope<SubmissionBufferPool> textUniformBufferPool;
    Ref<UniformBufferContent> textUniformBufferContent;

    Ref<RHITexture> whiteTexture;
  
    Ref<RHIVertexShader> vertexShader;
    Ref<RHIFragmentShader> fragmentShader;

    Ref<RHIGraphicsPipeline> pipeline;
    static constexpr uint32 maxChars = 10000;  // TODO: 优化，弹性大小，起始大小较小，超出时再分配内存
    static constexpr uint32 maxVertices = maxChars * 4;
    static constexpr uint32 maxIndices = maxChars * 6;
    static constexpr uint32 maxTextureSlots = 8;
    Ref<RHITexture> textureSlots[maxTextureSlots];

    Ref<Font> currentFont;

    uint32 textureSlotIndex = 1;
    TextVertex *textVertexBufferBase = nullptr;
    TextVertex *textVertexBufferPtr = nullptr;
    uint32 textIndexCount = 0;
};

class UIPass
{
  public:
    using PreparedDrawLists = std::vector<DrawElementList>;

    explicit UIPass(ImageFormat renderTargetFormat);

    void OnSubmitted(RHISubmissionId submission);

    PreparedDrawLists PrepareWindow(const Ref<Window> &window);

    void RenderPreparedWindow(const Ref<Window> &window, RHITexture *renderTarget,
                              PreparedDrawLists &lists);

    Scope<QuadPipeline> quadPipeline;
    Scope<TextPipeline> textPipeline;

    Scope<SubmissionBufferPool> uiUniformBufferPool;
    Ref<UniformBufferContent> uiUniformBufferContent;

}; 

}
