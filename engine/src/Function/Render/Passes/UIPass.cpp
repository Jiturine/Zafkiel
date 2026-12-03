#include "Function/Render/Passes/UIPass.h"
#include "Function/Render/Renderer.h"
#include "unicode/utf8.h"

namespace Zafkiel
{
QuadPipeline::QuadPipeline(ImageFormat renderTargetFormat)
{
    quadVertexBufferBase = new QuadVertex[maxVertices];

    RHIBufferDesc quadVertexBufferDesc
    {
        .size = maxVertices * sizeof(QuadVertex),
        .usages = BufferUsageFlags::VertexBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Dynamic,
    };
    quadVertexBufferPool = CreateScope<SubmissionBufferPool>(quadVertexBufferDesc);
    
    std::vector<uint32> indices(maxIndices);
    for (uint32 i = 0, offset = 0; i < maxIndices; i += 6, offset += 4)
    {
        indices[i] = offset;
        indices[i + 1] = offset + 1;
        indices[i + 2] = offset + 2;
        indices[i + 3] = offset + 2;
        indices[i + 4] = offset + 3;
        indices[i + 5] = offset;
    }

    RHIBufferDesc quadIndexBufferDesc
    {
        .size = maxIndices * sizeof(uint32),
        .usages = BufferUsageFlags::IndexBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Static,
    };
    quadIndexBuffer = GlobalRHICmdList->CreateBuffer(quadIndexBufferDesc, indices.data());

    RHITextureDesc desc
    {
        .width = 1,
        .height = 1,
        .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload,
        .initialState = RHITextureState::ShaderReadGraphics(),
    };
    uint32 whiteTextureData = 0xffffffff;
    Buffer buffer(whiteTextureData);
    whiteTexture = GlobalRHICmdList->CreateTexture(desc, buffer);

    quadVertexShader = GlobalRHI->CreateVertexShader("assets/shaders/QuadVS.glsl");
    quadFragmentShader = GlobalRHI->CreateFragmentShader("assets/shaders/QuadFS.glsl");

    RHIGraphicsPipelineDesc pipelineDesc
    {
        .shaders = {quadVertexShader.get(), quadFragmentShader.get()},
        .primitiveTopology = PrimitiveTopology::Triangles,
        .cullMode = CullMode::None,
        .frontFace = FrontFace::CounterClockWise,
        .depthTest = false,
        .renderTargetDesc
        {
            .colorAttachmentDescs
            {
                {
                    .format = renderTargetFormat,
                    .blendEnable = true,
                    .blendFunc = BlendFunc::Normal,
                    .sampleCount = 1,
                }
            }
        }
    };
    pipeline = GlobalRHI->CreateGraphicsPipeline(pipelineDesc);
}

QuadPipeline::~QuadPipeline()
{
    delete[] quadVertexBufferBase;
    quadVertexBufferBase = nullptr;
    quadVertexBufferPtr = nullptr;
}

void QuadPipeline::OnSubmitted(RHISubmissionId submission)
{
    quadVertexBufferPool->OnSubmitted(submission);
}

void QuadPipeline::Flush()
{
    if (quadIndexCount == 0)
        return;

    uint32 size = (quadVertexBufferPtr - quadVertexBufferBase) * sizeof(QuadVertex);
    Ref<RHIBuffer> vertexBuffer = quadVertexBufferPool->Acquire();
    GlobalRHICmdList->WriteBuffer(vertexBuffer.get(), Buffer(reinterpret_cast<uint8 *>(quadVertexBufferBase), size));

    for (uint32 index = 0; index < maxTextureSlots; index++)
    {
        pipeline->SetTexture(ShaderStage::Fragment, std::format("uTexture{}", index), textureSlots[index].get());
    }

    GlobalRHICmdList->BindGraphicsPipeline(pipeline.get());

    GlobalRHICmdList->DrawIndexed(vertexBuffer.get(), quadIndexBuffer.get(), quadIndexCount);
}

void QuadPipeline::StartBatch()
{
    for (auto index = 0; index < maxTextureSlots; index++)
    {
        textureSlots[index] = whiteTexture;
    }
    quadVertexBufferPtr = quadVertexBufferBase;
    quadIndexCount = 0;
    textureSlotIndex = 1;
}

void QuadPipeline::DrawQuad(const QuadProps &props)
{
    if (quadIndexCount >= maxIndices)
        FlushAndReset();

    uint32 textureIndex = 0;
    if (props.texture)
    {
        for (uint32 i = 1; i < textureSlotIndex; ++i)
        {
            if (textureSlots[i] == props.texture)
            {
                textureIndex = i;
                break;
            }
        }

        if (textureIndex == 0)
        {
            if (textureSlotIndex >= maxTextureSlots)
            {
                FlushAndReset();
            }
            textureIndex = textureSlotIndex;
            textureSlots[textureSlotIndex] = props.texture;
            textureSlotIndex++;
        }
    }

    glm::mat4 transform;
    if (props.transform == glm::mat4(1.0f))
    {
        transform = glm::translate(glm::mat4(1.0f), props.position) *
            glm::rotate(glm::mat4(1.0f), props.rotation, {0.0f, 0.0f, 1.0f}) *
            glm::scale(glm::mat4(1.0f), {props.size.x, props.size.y, 1.0f});
    }
    else
    {
        transform = props.transform;
    }

    for (int i = 0; i < 4; i++)
    {
        quadVertexBufferPtr->position = transform * quadVertexPositions[i];
        quadVertexBufferPtr->color = props.color;
        quadVertexBufferPtr->texCoord = quadTexCoords[i];
        if (props.flipTextureY)
            quadVertexBufferPtr->texCoord.y = 1.0f - quadVertexBufferPtr->texCoord.y;
        quadVertexBufferPtr->texIndex = textureIndex;
        quadVertexBufferPtr->entityID = 0;
        quadVertexBufferPtr++;
    }
    quadIndexCount += 6;
} 

TextPipeline::TextPipeline(ImageFormat renderTargetFormat)
{
    textVertexBufferBase = new TextVertex[maxVertices];

    RHIBufferDesc textVertexBufferDesc
    {
        .size = maxVertices * sizeof(TextVertex),
        .usages = BufferUsageFlags::VertexBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Dynamic,
    };
    textVertexBufferPool = CreateScope<SubmissionBufferPool>(textVertexBufferDesc);
    
    std::vector<uint32> indices(maxIndices);
    for (uint32 i = 0, offset = 0; i < maxIndices; i += 6, offset += 4)
    {
        indices[i] = offset;
        indices[i + 1] = offset + 1;
        indices[i + 2] = offset + 2;
        indices[i + 3] = offset + 2;
        indices[i + 4] = offset + 3;
        indices[i + 5] = offset;
    }

    RHIBufferDesc textIndexBufferDesc
    {
        .size = maxIndices * sizeof(uint32),
        .usages = BufferUsageFlags::IndexBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Static,
    };
    textIndexBuffer = GlobalRHICmdList->CreateBuffer(textIndexBufferDesc, indices.data());

    vertexShader = GlobalRHI->CreateVertexShader("assets/shaders/TextVS.glsl");
    fragmentShader = GlobalRHI->CreateFragmentShader("assets/shaders/TextFS.glsl");

    RHITextureDesc desc
    {
        .width = 1,
        .height = 1,
        .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::Sampled | ImageUsageFlags::Upload,
        .initialState = RHITextureState::ShaderReadGraphics(),
    };
    uint32 whiteTextureData = 0xffffffff;
    Buffer buffer(whiteTextureData);
    whiteTexture = GlobalRHICmdList->CreateTexture(desc, buffer);

    RHIGraphicsPipelineDesc pipelineDesc
    {
        .shaders = {vertexShader.get(), fragmentShader.get()},
        .primitiveTopology = PrimitiveTopology::Triangles,
        .cullMode = CullMode::None,
        .frontFace = FrontFace::CounterClockWise,
        .depthTest = false,
        .renderTargetDesc
        {
            .colorAttachmentDescs
            {
                {
                    .format = renderTargetFormat,
                    .blendEnable = true,
                    .blendFunc = BlendFunc::Normal,
                    .sampleCount = 1,
                }
            }
        }
    };
    pipeline = GlobalRHI->CreateGraphicsPipeline(pipelineDesc);

    auto textUBOType = fragmentShader->GetResourceTable().GetResourceType("TextUBO")->As<ShaderReflection::UniformBlock>();
    RHIBufferDesc textUniformBufferDesc
    {
        .size = textUBOType->GetSize(),
        .usages = BufferUsageFlags::UniformBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Dynamic,
    };
    textUniformBufferPool = CreateScope<SubmissionBufferPool>(textUniformBufferDesc);
    textUniformBufferContent = CreateRef<UniformBufferContent>(textUBOType);
}

TextPipeline::~TextPipeline()
{
    delete[] textVertexBufferBase;
    textVertexBufferBase = nullptr;
    textVertexBufferPtr = nullptr;
}

void TextPipeline::DrawString(const std::string &str, Ref<Font> font, float fontSize, const vec2 &pos, const vec3 &color)
{
    float xOffset = 0.0f;

    float baselineY = pos.y + font->GetAscender() * fontSize;

    const char *s = str.data();
    int32_t length = (int32_t)str.size();
    int32_t i = 0;

    while (i < length)
    {
        UChar32 ch;
        U8_NEXT(s, i, length, ch);

        auto glyphData = font->GetGlyphData(ch);
        if (!glyphData)
            glyphData = font->GetGlyphData('?');
        if (!glyphData)
        {
            Log::Error("Invalid Character in Font!");
            return;
        }

        if (font != currentFont)
        {
            FlushAndReset();
            currentFont = font;
        }

        if (textIndexCount + 6 > maxIndices)
        {
            FlushAndReset();
            currentFont = font;
        }

        RHITexture *atlasTexture = font->GetFontAtlasTexture(glyphData->altasIndex);
        uint32 textureIndex = 0;
        for (uint32 slot = 1; slot < textureSlotIndex; ++slot)
        {
            if (textureSlots[slot].get() == atlasTexture)
            {
                textureIndex = slot;
                break;
            }
        }
        if (textureIndex == 0)
        {
            if (textureSlotIndex >= maxTextureSlots)
            {
                FlushAndReset();
                currentFont = font;
            }
            textureIndex = textureSlotIndex++;
            textureSlots[textureIndex] = atlasTexture;
        }

        vec4 charVertexPositions[4] =
        {
            vec4(glyphData->planeCoordMin, 0.0f, 1.0f),
            vec4(glyphData->planeCoordMax.x, glyphData->planeCoordMin.y, 0.0f, 1.0f),
            vec4(glyphData->planeCoordMax, 0.0f, 1.0f),
            vec4(glyphData->planeCoordMin.x, glyphData->planeCoordMax.y, 0.0f, 1.0f),
        };

        vec2 charTexCoords[4] =
        {
            glyphData->atlasCoordMin,
            vec2(glyphData->atlasCoordMax.x, glyphData->atlasCoordMin.y),
            glyphData->atlasCoordMax,
            vec2(glyphData->atlasCoordMin.x, glyphData->atlasCoordMax.y),
        };

        for (int v = 0; v < 4; v++)
        {
            vec3 planeCoordPos = glm::scale(mat4(1.0f), vec3(fontSize, fontSize, 1.0f)) * charVertexPositions[v];
            textVertexBufferPtr->position = vec3(pos.x + xOffset + planeCoordPos.x, baselineY - planeCoordPos.y, 0.0f);
            textVertexBufferPtr->color = vec4(color, 1.0f);
            textVertexBufferPtr->texCoord = charTexCoords[v];
            textVertexBufferPtr->texIndex = textureIndex;
            textVertexBufferPtr->entityID = 0;
            textVertexBufferPtr++;
        }
        textIndexCount += 6;

        if (i < length)
        {
            int32_t peekI = i;
            UChar32 nextCh;
            U8_NEXT(s, peekI, length, nextCh);
            float advance = glyphData->advance + font->GetKerning(glyphData->codepoint, nextCh);
            xOffset += advance * fontSize;
        }
        else
        {
            float charWidth = glyphData->planeCoordMax.x - glyphData->planeCoordMin.x;
            xOffset += charWidth * fontSize;
        }
    }
}

void TextPipeline::Flush()
{
    if (textIndexCount == 0)
    {
        return;
    }

    uint32 size = (textVertexBufferPtr - textVertexBufferBase) * sizeof(TextVertex);

    Ref<RHIBuffer> vertexBuffer = textVertexBufferPool->Acquire();
    GlobalRHICmdList->WriteBuffer(vertexBuffer.get(), Buffer(reinterpret_cast<uint8 *>(textVertexBufferBase), size));

    if (currentFont)
    {
        textUniformBufferContent->SetParameter("pxRange", currentFont->GetPixelRange(), ShaderFundamentalType::Float);
    }

    Ref<RHIBuffer> uniformBuffer = textUniformBufferPool->Acquire();
    GlobalRHICmdList->UpdateUniformBuffer(uniformBuffer.get(), textUniformBufferContent->GetData());
    pipeline->SetUniformBuffer(ShaderStage::Fragment, "uText", uniformBuffer.get());

    for (uint32 index = 0; index < maxTextureSlots; index++)
    {
        pipeline->SetTexture(ShaderStage::Fragment, std::format("uTexture{}", index), textureSlots[index].get());
    }

    GlobalRHICmdList->BindGraphicsPipeline(pipeline.get());

    GlobalRHICmdList->DrawIndexed(vertexBuffer.get(), textIndexBuffer.get(), textIndexCount);
}

void TextPipeline::OnSubmitted(RHISubmissionId submission)
{
    textVertexBufferPool->OnSubmitted(submission);
    textUniformBufferPool->OnSubmitted(submission);
}

void TextPipeline::StartBatch()
{
    currentFont = nullptr;  // 重置当前字体，避免使用失效指针
    for (auto index = 0; index < maxTextureSlots; index++)
    {
        textureSlots[index] = whiteTexture;
    }
    textVertexBufferPtr = textVertexBufferBase;
    textIndexCount = 0;
    textureSlotIndex = 1;
}

UIPass::UIPass(ImageFormat renderTargetFormat)
{
    quadPipeline = CreateScope<QuadPipeline>(renderTargetFormat);

    textPipeline = CreateScope<TextPipeline>(renderTargetFormat);

    auto uiuboType = quadPipeline->quadVertexShader->GetResourceTable().GetResourceType("UIUBO")->As<ShaderReflection::UniformBlock>();

    RHIBufferDesc quadUniformBufferDesc 
    {
        .size = uiuboType->GetSize(),
        .usages = BufferUsageFlags::UniformBuffer | BufferUsageFlags::CPUAccessible | BufferUsageFlags::Dynamic,
    };
    uiUniformBufferPool = CreateScope<SubmissionBufferPool>(quadUniformBufferDesc);

    uiUniformBufferContent = CreateRef<UniformBufferContent>(uiuboType);

}

void UIPass::OnSubmitted(RHISubmissionId submission)
{
    quadPipeline->OnSubmitted(submission);
    textPipeline->OnSubmitted(submission);
    uiUniformBufferPool->OnSubmitted(submission);
}

UIPass::PreparedDrawLists UIPass::PrepareWindow(const Ref<Window> &window)
{
    PreparedDrawLists lists;
    window->DrawWindow(lists);
    for (auto &drawElementList : lists)
    {
        drawElementList.GenerateBatches();
        for (const auto &batch : drawElementList.GetBatches())
        {
            if (batch.type != DrawElementList::DrawElementType::Text) continue;
            for (const auto &element : batch.elements)
            {
                const auto &textElement = static_cast<const DrawElementList::TextElement &>(*element);
                textElement.font->EnsureGlyphs(textElement.str);
            }
        }
    }
    return lists;
}

void UIPass::RenderPreparedWindow(const Ref<Window> &window, RHITexture *renderTarget,
                                  PreparedDrawLists &lists)
{
    if (!renderTarget) Log::Fatal("UI render pass requires a render target");
    const RHITextureState attachmentState = RHITextureState::ColorAttachmentWrite();
    RHIRenderPassInfo beginInfo
    {
        .colorAttachments
        {
            {
                .texture = renderTarget,
                .clearValue = { .vec4Value = vec4(0, 0, 0, 1) },
                .initialState = attachmentState,
                .finalState = attachmentState
            }
        }
    };
    mat4 viewMatrix = Maths::LookAt(vec3(0, 0, 1), vec3(0, 0, 0), vec3(0, 1, 0));
    mat4 orthoProjMatrix = Maths::Ortho(0, window->GetWidth(), 0, window->GetHeight(), 0.1f, 100.0f);
    mat4 viewProj = orthoProjMatrix * viewMatrix;

    uiUniformBufferContent->SetParameter("viewProjection", viewProj, ShaderFundamentalType::Mat4);

    Ref<RHIBuffer> uiUniformBuffer = uiUniformBufferPool->Acquire();
    GlobalRHICmdList->UpdateUniformBuffer(uiUniformBuffer.get(), uiUniformBufferContent->GetData());
    GlobalRHICmdList->SetStaticUniformBuffer("uUIUBO", uiUniformBuffer.get());
    
    GlobalRHICmdList->BeginRenderPass(beginInfo);
    
    for (auto &drawElementList : lists)
    {
        for (auto &batch : drawElementList.GetBatches())
        {
            const ClipRect &clipRect = drawElementList.GetClipState(batch.clipStateId).rect;
            const int32 targetWidth = static_cast<int32>(window->GetWidth());
            const int32 targetHeight = static_cast<int32>(window->GetHeight());
            const int32 left = std::clamp(static_cast<int32>(std::floor(clipRect.minimum.x)), 0, targetWidth);
            const int32 top = std::clamp(static_cast<int32>(std::floor(clipRect.minimum.y)), 0, targetHeight);
            const int32 right = std::clamp(static_cast<int32>(std::ceil(clipRect.maximum.x)), 0, targetWidth);
            const int32 bottom = std::clamp(static_cast<int32>(std::ceil(clipRect.maximum.y)), 0, targetHeight);

            GlobalRHICmdList->SetScissorRect({
                .x = left,
                .y = top,
                .width = static_cast<uint32>(std::max(0, right - left)),
                .height = static_cast<uint32>(std::max(0, bottom - top)),
            });

            switch (batch.type)
            {
                using enum DrawElementList::DrawElementType;
            case Quad:
            {
                quadPipeline->StartBatch();
                for (auto &element : batch.elements)
                {
                    auto &quadElement = element.As<DrawElementList::QuadElement>();
                    RHITexture *resolvedTexture = quadElement.ResolveTexture();
                    if (quadElement.textureSource && !resolvedTexture) continue;
                    quadPipeline->DrawQuad({
                        .position = vec3((quadElement.quadPosMin + quadElement.quadPosMax) / 2.0f, 0.0f),
                        .size = (quadElement.quadPosMax - quadElement.quadPosMin),
                        .color = quadElement.color,
                        .texture = resolvedTexture,
                        .flipTextureY = quadElement.flipTextureY,
                        .rotation = quadElement.rotation,
                    });
                }
                quadPipeline->EndBatch();
                break;
            }
            case Text:
            {
                textPipeline->StartBatch();
                for (auto &element : batch.elements)
                {
                    auto &textElement = element.As<DrawElementList::TextElement>();
                    textPipeline->DrawString(
                        textElement.str,
                        textElement.font,
                        textElement.fontSize,
                        textElement.pos,
                        textElement.color
                    );
                }
                textPipeline->EndBatch();
                break;
            }
            }
        }
    }
    GlobalRHICmdList->EndRenderPass();
}

}
