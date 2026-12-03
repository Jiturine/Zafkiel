#include "Function/RHI/Backends/OpenGL/OpenGLCommandList.h"
#include "Function/RHI/Backends/OpenGL/OpenGLBuffer.h"
#include "Function/RHI/Backends/OpenGL/OpenGLPipeline.h"
#include "Function/RHI/Backends/OpenGL/OpenGLRHI.h"
#include "Function/RHI/Backends/OpenGL/OpenGLViewport.h"
#include "Function/RHI/Backends/OpenGL/OpenGLTexture.h"
#include <glad/glad.h>

namespace Zafkiel
{

OpenGLGraphicsContext::~OpenGLGraphicsContext()
{
    for (const PendingSubmission &pending : pendingSubmissions)
        glDeleteSync(pending.fence);
    if (drawVertexArray != 0)
        glDeleteVertexArrays(1, &drawVertexArray);
}

RHISubmitResult OpenGLGraphicsContext::Submit()
{
    const RHISubmissionId submission = ++lastSubmittedSubmission;
    GLsync fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    if (!fence)
        Log::Fatal("Failed to create OpenGL submission fence");

    // 即使后续没有交换窗口缓冲区，也要确保驱动收到这个同步栅栏。
    glFlush();
    pendingSubmissions.push_back({submission, fence});
    PollCompletedSubmissions();
    return {submission};
}

void OpenGLGraphicsContext::PollCompletedSubmissions() const
{
    while (!pendingSubmissions.empty())
    {
        PendingSubmission &pending = pendingSubmissions.front();
        const GLenum result = glClientWaitSync(pending.fence, 0, 0);
        if (result == GL_TIMEOUT_EXPIRED)
            break;
        if (result == GL_WAIT_FAILED)
            Log::Fatal("Failed to query OpenGL submission fence");

        completedSubmission = pending.submission;
        glDeleteSync(pending.fence);
        pendingSubmissions.pop_front();
    }
}

RHISubmissionId OpenGLGraphicsContext::GetCompletedSubmission() const
{
    PollCompletedSubmissions();
    return completedSubmission;
}

void OpenGLGraphicsContext::WaitForSubmission(RHISubmissionId submission) const
{
    if (submission == 0 || completedSubmission >= submission)
        return;
    if (submission > lastSubmittedSubmission)
        Log::Fatal("Cannot wait for an OpenGL submission that has not been submitted");

    while (completedSubmission < submission && !pendingSubmissions.empty())
    {
        PendingSubmission &pending = pendingSubmissions.front();
        const GLenum result = glClientWaitSync(pending.fence, GL_SYNC_FLUSH_COMMANDS_BIT, GL_TIMEOUT_IGNORED);
        if (result == GL_TIMEOUT_EXPIRED)
            continue; // 等待超时不代表 GPU 已完成该次提交，必须继续等待。
        if (result != GL_ALREADY_SIGNALED && result != GL_CONDITION_SATISFIED)
            Log::Fatal("Failed waiting for OpenGL submission fence");

        completedSubmission = pending.submission;
        glDeleteSync(pending.fence);
        pendingSubmissions.pop_front();
    }
}

static void ClearColor(uint32 attachmentIndex, ImageFormat format, ClearValue value)
{
    switch (format)
    {
        using enum ImageFormat;
    case R8:
    case R8_sRGB:
        glClearBufferfv(GL_COLOR, attachmentIndex, &value.floatValue);
        break;
    case RG8:
    case RG8_sRGB:
        glClearBufferfv(GL_COLOR, attachmentIndex, (float*)&value.vec2Value);
        break;
    case BGR8:
    case RGB8:
    case RGB8_sRGB:
    case BGR8_sRGB:
    case RGB16F:
    case RGB32F:
        glClearBufferfv(GL_COLOR, attachmentIndex, (float*)&value.vec3Value);
        break;
    case BGRA8:
    case RGBA8:
    case RGBA8_sRGB:
    case BGRA8_sRGB:
    case RGBA16F:
    case RGBA32F:
        glClearBufferfv(GL_COLOR, attachmentIndex, (float*)&value.vec4Value);
        break;
    case R32UI:
        glClearBufferuiv(GL_COLOR, attachmentIndex, &value.uintValue);
        break;
    case R32F:
        glClearBufferfv(GL_COLOR, attachmentIndex, &value.floatValue);
        break;
    default:
        Log::Error("Unsupported OpenGL color clear format");
        break;
    }
}

static void ClearDepthStencil(ImageFormat format, ClearValue value)
{
    if (format == ImageFormat::DEPTH24STENCIL8)
        glClearBufferfi(GL_DEPTH_STENCIL, 0, value.floatValue, value.uintValue);
    else if (format == ImageFormat::DEPTH32F)
        glClearBufferfv(GL_DEPTH, 0, &value.floatValue);
    else
        Log::Fatal("OpenGL depth attachment has a non-depth format");
}

void OpenGLGraphicsContext::WriteBuffer(RHIBuffer *buffer, Buffer data)
{
    auto glBuffer = static_cast<OpenGLBuffer *>(buffer);

    // 使用DSA方法避免buffer绑定状态问题
    glNamedBufferSubData(glBuffer->GetHandle(), 0, data.Size<uint8>(), data.Data<uint8>());
}

void OpenGLGraphicsContext::UpdateUniformBuffer(RHIBuffer *uniformBuffer, Buffer data)
{
    auto glUniformBuffer = static_cast<OpenGLBuffer *>(uniformBuffer);

    // 使用DSA方法避免buffer绑定状态问题
    glNamedBufferSubData(glUniformBuffer->GetHandle(), 0, data.Size<uint8>(), data.Data<uint8>());
}

void OpenGLGraphicsContext::UpdateTexture2D(RHITexture *texture, const RHITextureUpdateRegion &region, Buffer data)
{
    auto *openGLTexture = static_cast<OpenGLTextureBase *>(texture);
    const OpenGLImageFormat format = ImageFormatToOpenGLType(texture->GetFormat());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTextureSubImage2D(
        openGLTexture->GetHandle(), 0,
        region.x, region.y, region.width, region.height,
        format.dataFormat, format.dataType, data.Data<void>());
}

void OpenGLGraphicsContext::CopyTextureToBuffer(
    RHITexture *texture, RHIBuffer *buffer, const RHITextureToBufferCopyRegion &region)
{
    if (currentFrameBuffer)
        Log::Fatal("OpenGL texture-to-buffer copy cannot execute inside a render pass");

    auto *openGLTexture = static_cast<OpenGLTextureBase *>(texture);
    auto *openGLBuffer = static_cast<OpenGLBuffer *>(buffer);
    const OpenGLImageFormat format = ImageFormatToOpenGLType(texture->GetFormat());
    const uint64 copySizeBytes = static_cast<uint64>(region.width) * region.height *
                                 ImageFormatToBytes(texture->GetFormat());
    if (copySizeBytes > static_cast<uint64>(std::numeric_limits<GLsizei>::max()))
        Log::Fatal("OpenGL texture-to-buffer copy exceeds GLsizei");
    const GLsizei copySize = static_cast<GLsizei>(copySizeBytes);

    GLint previousPixelPackBuffer = 0;
    GLint previousPackAlignment = 0;
    GLint previousPackRowLength = 0;
    GLint previousPackImageHeight = 0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPixelPackBuffer);
    glGetIntegerv(GL_PACK_ALIGNMENT, &previousPackAlignment);
    glGetIntegerv(GL_PACK_ROW_LENGTH, &previousPackRowLength);
    glGetIntegerv(GL_PACK_IMAGE_HEIGHT, &previousPackImageHeight);

    glBindBuffer(GL_PIXEL_PACK_BUFFER, openGLBuffer->GetHandle());
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glPixelStorei(GL_PACK_IMAGE_HEIGHT, 0);
    glGetTextureSubImage(
        openGLTexture->GetHandle(), 0,
        region.textureX, region.textureY, 0,
        region.width, region.height, 1,
        format.dataFormat, format.dataType, copySize,
        reinterpret_cast<void *>(static_cast<uintptr_t>(region.bufferOffset)));

    glBindBuffer(GL_PIXEL_PACK_BUFFER, previousPixelPackBuffer);
    glPixelStorei(GL_PACK_ALIGNMENT, previousPackAlignment);
    glPixelStorei(GL_PACK_ROW_LENGTH, previousPackRowLength);
    glPixelStorei(GL_PACK_IMAGE_HEIGHT, previousPackImageHeight);
}

ScopedBuffer OpenGLGraphicsContext::ReadBuffer(RHIBuffer *buffer, uint32 offset, uint32 size)
{
    if (currentFrameBuffer)
        Log::Fatal("OpenGL buffer read cannot execute inside a render pass");
    auto *openGLBuffer = static_cast<OpenGLBuffer *>(buffer);
    ScopedBuffer result(size);
    glGetNamedBufferSubData(openGLBuffer->GetHandle(), offset, size, result.Data<uint8>());
    return result;
}

void OpenGLGraphicsContext::ResourceBarrier(const std::vector<RHITextureBarrier> &textureBarriers,
                                            const std::vector<RHIBufferBarrier> &bufferBarriers)
{
    GLbitfield barrierBits = 0;
    auto collectDestinationAccess = [&barrierBits](RHIAccessFlags access)
    {
        if (EnumHasAnyFlags(access, RHIAccessFlags::VertexAttributeRead)) barrierBits |= GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT;
        if (EnumHasAnyFlags(access, RHIAccessFlags::IndexRead)) barrierBits |= GL_ELEMENT_ARRAY_BARRIER_BIT;
        if (EnumHasAnyFlags(access, RHIAccessFlags::UniformRead)) barrierBits |= GL_UNIFORM_BARRIER_BIT;
        if (EnumHasAnyFlags(access, RHIAccessFlags::ShaderRead | RHIAccessFlags::ShaderWrite))
            barrierBits |= GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT;
        if (EnumHasAnyFlags(access, RHIAccessFlags::ColorAttachmentRead | RHIAccessFlags::ColorAttachmentWrite |
                                    RHIAccessFlags::DepthStencilAttachmentRead | RHIAccessFlags::DepthStencilAttachmentWrite))
            barrierBits |= GL_FRAMEBUFFER_BARRIER_BIT;
        if (EnumHasAnyFlags(access, RHIAccessFlags::TransferRead | RHIAccessFlags::TransferWrite))
            barrierBits |= GL_TEXTURE_UPDATE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT;
        if (EnumHasAnyFlags(access, RHIAccessFlags::IndirectCommandRead)) barrierBits |= GL_COMMAND_BARRIER_BIT;
    };

    for (const RHITextureBarrier &barrier : textureBarriers)
    {
        if (!barrier.texture) Log::Fatal("OpenGL texture barrier requires a texture");
        collectDestinationAccess(barrier.after.access);
    }
    for (const RHIBufferBarrier &barrier : bufferBarriers)
    {
        if (!barrier.buffer) Log::Fatal("OpenGL buffer barrier requires a buffer");
        collectDestinationAccess(barrier.after.access);
    }

    if (barrierBits != 0)
        glMemoryBarrier(barrierBits);
}

void OpenGLGraphicsContext::BeginRenderPass(const RHIRenderPassInfo &renderPassInfo)
{
    if (currentFrameBuffer)
        Log::Fatal("Cannot begin an OpenGL render pass while another pass is active");
    OpenGLRenderTargetInfo renderTargetInfo(renderPassInfo);
    auto frameBuffer = rhi.GetFrameBufferManager().GetOrCreateFramebuffer(renderTargetInfo, renderPassInfo);

    glBindFramebuffer(GL_FRAMEBUFFER, frameBuffer->GetHandle());
    glViewport(0, 0, frameBuffer->GetWidth(), frameBuffer->GetHeight());
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, frameBuffer->GetWidth(), frameBuffer->GetHeight());

    // 启用颜色写入
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    // glClearBuffer* 会遵循对应的写入掩码，而前一个 UI 或后处理管线可能关闭了深度写入。
    // 因此清除附件之前就要设置好相关状态，不能等到绑定下一个图形管线时才恢复。
    glDepthMask(GL_TRUE);
    glStencilMask(~0u);

    for (auto [colorAttachmentIndex, colorAttachmentInfo] : std::views::enumerate(renderPassInfo.colorAttachments))
    {
        if (colorAttachmentInfo.loadOp == RHILoadOp::Clear)
            ClearColor(colorAttachmentIndex, colorAttachmentInfo.texture->GetFormat(), colorAttachmentInfo.clearValue);
    }
    if (renderPassInfo.depthStencilAttachment.has_value() &&
        renderPassInfo.depthStencilAttachment.value().loadOp == RHILoadOp::Clear)
    {
        const auto &attachment = renderPassInfo.depthStencilAttachment.value();
        ClearDepthStencil(attachment.texture->GetFormat(), attachment.clearValue);
    }

    currentFrameBuffer = frameBuffer;
}

void OpenGLGraphicsContext::EndRenderPass()
{
    if (!currentFrameBuffer)
        Log::Fatal("Cannot end an OpenGL render pass when none is active");
    // 裁剪矩形属于 RenderPass 状态；不能让最后一个 UI 裁剪区域影响
    // 后续 Present() 中的帧缓冲拷贝。
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    currentFrameBuffer = nullptr;
    currentPipeline = nullptr;
}

void OpenGLGraphicsContext::BindGraphicsPipeline(RHIGraphicsPipeline *pipeline)
{
    if (!currentFrameBuffer)
        Log::Fatal("An OpenGL graphics pipeline must be bound inside a render pass");
    if (!pipeline) Log::Fatal("Cannot bind a null OpenGL graphics pipeline");
    if (auto cullFace = CullModeToOpenGLType(pipeline->GetCullMode()))
    {
        glEnable(GL_CULL_FACE);
        glCullFace(cullFace);
    }
    else
    {
        glDisable(GL_CULL_FACE);
    }
    glFrontFace(FrontFaceToOpenGLType(pipeline->GetFrontFace()));

    glPolygonMode(GL_FRONT_AND_BACK, PolygonModeToOpenGLType(pipeline->GetPolygonMode()));

    // 设置深度测试
    if (pipeline->IsDepthTestOn())
    {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
    }
    else
    {
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
    }

    auto &renderTargetDesc = pipeline->GetDesc().renderTargetDesc;
    for (int i = 0; i < renderTargetDesc.colorAttachmentDescs.size(); i++)
    {
        auto &colorAttachmentDesc = renderTargetDesc.colorAttachmentDescs[i];
        if (colorAttachmentDesc.blendEnable)
        {
            if (colorAttachmentDesc.blendFunc == BlendFunc::Normal)
            {
                glEnablei(GL_BLEND, i);
                glBlendFunci(i, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            }
            else { Log::Error("Unsupported OpenGL blend function"); return; }
        }
        else
        {
            glDisablei(GL_BLEND, i);
        }
    }

    glUseProgram(static_cast<OpenGLGraphicsPipeline *>(pipeline)->GetShaderProgram());

    currentPipeline = static_cast<OpenGLGraphicsPipeline *>(pipeline);
    currentComputePipeline = nullptr;

    ApplyStaticUniformBuffers(pipeline->GetShaders()[ShaderStage::Vertex]);
    ApplyStaticUniformBuffers(pipeline->GetShaders()[ShaderStage::Fragment]);
}

void OpenGLGraphicsContext::BindComputePipeline(RHIComputePipeline *pipeline)
{
    if (currentFrameBuffer)
        Log::Fatal("An OpenGL compute pipeline cannot be bound inside a render pass");
    if (!pipeline) Log::Fatal("Cannot bind a null OpenGL compute pipeline");
    currentComputePipeline = static_cast<OpenGLComputePipeline *>(pipeline);
    currentPipeline = nullptr;
    glUseProgram(currentComputePipeline->GetShaderProgram());
}

void OpenGLGraphicsContext::Dispatch(uint32 groupCountX, uint32 groupCountY, uint32 groupCountZ)
{
    if (currentFrameBuffer || !currentComputePipeline)
        Log::Fatal("OpenGL Dispatch requires a compute pipeline outside a render pass");
    currentComputePipeline->SetPendingResources();
    glDispatchCompute(groupCountX, groupCountY, groupCountZ);
}

void OpenGLGraphicsContext::DrawIndexed(RHIBuffer *vertexBuffer, RHIBuffer *indexBuffer, uint32 indexCount)
{
    if (!currentFrameBuffer || !currentPipeline)
        Log::Fatal("OpenGL DrawIndexed requires an active render pass and graphics pipeline");
    if (!vertexBuffer || !indexBuffer)
        Log::Fatal("OpenGL DrawIndexed requires non-null vertex and index buffers");
    if (indexCount != 0 && static_cast<uint64>(indexCount) * sizeof(uint32) > indexBuffer->GetSize())
        Log::Fatal("OpenGL DrawIndexed index count exceeds the index buffer");

    currentPipeline->SetPendingResources();

    auto glVertexBuffer = static_cast<OpenGLBuffer *>(vertexBuffer);
    auto glIndexBuffer = static_cast<OpenGLBuffer *>(indexBuffer);

    auto vertexShader = currentPipeline->GetShaders()[ShaderStage::Vertex];
    const auto &vertexInput = static_cast<RHIVertexShader *>(vertexShader)->GetVertexInput();

    if (drawVertexArray == 0)
        glCreateVertexArrays(1, &drawVertexArray);
    glBindVertexArray(drawVertexArray);
    glVertexArrayElementBuffer(drawVertexArray, glIndexBuffer->GetHandle());
    glVertexArrayVertexBuffer(drawVertexArray, 0, glVertexBuffer->GetHandle(), 0, vertexInput.stride);

    for (uint32 location : enabledVertexAttributes)
        glDisableVertexArrayAttrib(drawVertexArray, location);
    enabledVertexAttributes.clear();

    for (auto &element : vertexInput.inputs)
    {
        const uint32 columnCount = element.type == ShaderFundamentalType::Mat3 ? 3u :
                                   element.type == ShaderFundamentalType::Mat4 ? 4u : 1u;
        const uint32 componentCount = element.type == ShaderFundamentalType::Mat3 ? 3u :
                                      element.type == ShaderFundamentalType::Mat4 ? 4u : ShaderDataTypeCount(element.type);
        switch (element.type)
        {
            using enum ShaderFundamentalType;
        case Float: case Float2: case Float3: case Float4:
        case Mat3: case Mat4:
            {
                for (uint32 column = 0; column < columnCount; ++column)
                {
                    const uint32 location = element.location + column;
                    glEnableVertexArrayAttrib(drawVertexArray, location);
                    glVertexArrayAttribFormat(drawVertexArray, location, componentCount,
                                              ShaderDataTypeToOpenGLBaseType(element.type), GL_FALSE,
                                              element.offset + column * componentCount * sizeof(float));
                    glVertexArrayAttribBinding(drawVertexArray, location, 0);
                    enabledVertexAttributes.push_back(location);
                }
            }
            break;
        case Int: case Int2: case Int3: case Int4:
        case UInt: case UInt2: case UInt3: case UInt4:
        case Bool:
            {
                glEnableVertexArrayAttrib(drawVertexArray, element.location);
                glVertexArrayAttribIFormat(drawVertexArray, element.location, componentCount,
                                           ShaderDataTypeToOpenGLBaseType(element.type), element.offset);
                glVertexArrayAttribBinding(drawVertexArray, element.location, 0);
                enabledVertexAttributes.push_back(element.location);
            }
            break;

        default: Log::Error("Unsupported OpenGL vertex input type"); return;
        }

    }

    if (indexCount == 0)
    {
        glDrawElements(PrimitiveTopologyToOpenGLType(currentPipeline->GetPrimitiveTopology()),
            indexBuffer->GetSize() / sizeof(uint32), GL_UNSIGNED_INT, nullptr);
    }
    else
    {
        glDrawElements(PrimitiveTopologyToOpenGLType(currentPipeline->GetPrimitiveTopology()),
            indexCount, GL_UNSIGNED_INT, nullptr);
    }
}

void OpenGLGraphicsContext::SetStaticUniformBuffer(const std::string &name, RHIBuffer *uniformBuffer) 
{
    staticUniformBuffers[name] = uniformBuffer;
}

void OpenGLGraphicsContext::SetScissorRect(const RHIScissorRect &rect)
{
    if (!currentFrameBuffer) Log::Fatal("OpenGL scissor requires an active render pass");
    const int32 flippedY = static_cast<int32>(currentFrameBuffer->GetHeight()) - rect.y - static_cast<int32>(rect.height);
    glScissor(rect.x, flippedY, rect.width, rect.height);
}

void OpenGLGraphicsContext::Present(RHIViewport *viewport)
{
    auto openGLViewport = static_cast<OpenGLViewport *>(viewport);

    if (currentViewport != openGLViewport)
    {
        if (!SDL_GL_MakeCurrent(openGLViewport->GetPlatformWindow()->GetHandle(), rhi.GetGLContext()))
            Log::Fatal("{}", std::format("Failed to activate OpenGL viewport context: {}", SDL_GetError()));
        currentViewport = openGLViewport;
    }

    auto backendTexture = openGLViewport->GetBackendTexture();
    if (backendTexture)
    {
        const uint32 textureWidth = backendTexture->GetWidth();
        const uint32 textureHeight = backendTexture->GetHeight();
        int pixelWidth = 0;
        int pixelHeight = 0;
        if (!SDL_GetWindowSizeInPixels(openGLViewport->GetPlatformWindow()->GetHandle(), &pixelWidth, &pixelHeight))
            Log::Fatal("{}", std::format("Failed to query OpenGL viewport size: {}", SDL_GetError()));
        glBlitNamedFramebuffer(
            openGLViewport->GetPresentFramebuffer(),
            0,        // 写FBO（0表示默认帧缓冲区/屏幕）
            0, 0, textureWidth, textureHeight,  // 源矩形
            0, 0, pixelWidth, pixelHeight,  // 目标矩形
            GL_COLOR_BUFFER_BIT,        // 复制颜色缓冲
            GL_NEAREST                  // 过滤方式
        );
    }

    if (!SDL_GL_SwapWindow(openGLViewport->GetPlatformWindow()->GetHandle()))
        Log::Fatal("{}", std::format("Failed to present OpenGL viewport: {}", SDL_GetError()));
}

void OpenGLGraphicsContext::ApplyStaticUniformBuffers(RHIShader *shader)
{
    for (auto staticUniformBufferName : shader->GetResourceTable().staticUniformBuffers)
    {
        const auto found = staticUniformBuffers.find(staticUniformBufferName);
        if (found == staticUniformBuffers.end() || !found->second)
            Log::Fatal("{}", "Missing static OpenGL uniform buffer: " + staticUniformBufferName);
        currentPipeline->SetUniformBuffer(shader->GetShaderStage(), staticUniformBufferName, found->second);
    }
}

}
