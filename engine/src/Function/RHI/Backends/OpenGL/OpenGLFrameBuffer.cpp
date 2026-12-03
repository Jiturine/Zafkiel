#include "Function/RHI/Backends/OpenGL/OpenGLFrameBuffer.h"
#include "Function/RHI/Backends/OpenGL/OpenGLTexture.h"
#include "Function/RHI/RHIResources.h"
#include "Core/Base/Crc.h"

namespace Zafkiel
{

OpenGLRenderTargetInfo::OpenGLRenderTargetInfo(const RHIRenderPassInfo &renderPassInfo)
{
    const size_t totalAttachments = renderPassInfo.colorAttachments.size() +
                                    (renderPassInfo.depthStencilAttachment ? 1 : 0);
    if (totalAttachments == 0) Log::Fatal("An OpenGL render pass requires at least one attachment");
    if (totalAttachments > MaxRenderTargets)
        Log::Fatal("OpenGL render pass attachment count exceeds MaxRenderTargets");

    OpenGLRenderPassHashStruct hashStruct;

    hashStruct.attachmentCount = renderPassInfo.colorAttachments.size()
                               + (renderPassInfo.depthStencilAttachment.has_value() ? 1 : 0);
    attachmentCount = hashStruct.attachmentCount;

    uint32 width = 0;
    uint32 height = 0;
    auto validate = [&](RHITexture *texture)
    {
        if (!texture) Log::Fatal("OpenGL render pass contains a null attachment");
        if (width == 0)
        {
            width = texture->GetWidth();
            height = texture->GetHeight();
            sampleCount = texture->GetSampleCount();
        }
        else if (texture->GetWidth() != width || texture->GetHeight() != height ||
                 texture->GetSampleCount() != sampleCount)
        {
            Log::Fatal("All OpenGL render pass attachments must have identical dimensions and sample counts");
        }
    };
    
    for (uint32 i = 0; i < renderPassInfo.colorAttachments.size(); i++)
    {
        validate(renderPassInfo.colorAttachments[i].texture);
        if (!EnumHasAnyFlags(renderPassInfo.colorAttachments[i].texture->GetDesc().usages,
                             ImageUsageFlags::ColorAttachment))
            Log::Fatal("OpenGL color attachment texture lacks ColorAttachment usage");
        if (renderPassInfo.colorAttachments[i].texture->GetFormat() == ImageFormat::DEPTH24STENCIL8 ||
            renderPassInfo.colorAttachments[i].texture->GetFormat() == ImageFormat::DEPTH32F)
            Log::Fatal("OpenGL color attachment uses a depth format");
        colorAttachmentFormats.push_back(renderPassInfo.colorAttachments[i].texture->GetFormat());

        hashStruct.formats[i] = colorAttachmentFormats[i];
    }
    if (renderPassInfo.depthStencilAttachment.has_value())
    {
        validate(renderPassInfo.depthStencilAttachment->texture);
        if (!EnumHasAnyFlags(renderPassInfo.depthStencilAttachment->texture->GetDesc().usages,
                             ImageUsageFlags::DepthAttachment))
            Log::Fatal("OpenGL depth attachment texture lacks DepthAttachment usage");
        if (renderPassInfo.depthStencilAttachment->texture->GetFormat() != ImageFormat::DEPTH24STENCIL8 &&
            renderPassInfo.depthStencilAttachment->texture->GetFormat() != ImageFormat::DEPTH32F)
            Log::Fatal("OpenGL depth attachment uses a color format");
        depthStencilAttachmentFormat = renderPassInfo.depthStencilAttachment->texture->GetFormat();
        
        uint32 index = renderPassInfo.colorAttachments.size();
        hashStruct.formats[index] = renderPassInfo.depthStencilAttachment.value().texture->GetFormat();
    }

    hashStruct.sampleCount = sampleCount;
    key = hashStruct;
}

OpenGLFrameBuffer::OpenGLFrameBuffer(const RHIRenderPassInfo &renderPassInfo)
{
    glCreateFramebuffers(1, &handle);

    if (!renderPassInfo.colorAttachments.empty())
    {
        width = renderPassInfo.colorAttachments[0].texture->GetWidth();
        height = renderPassInfo.colorAttachments[0].texture->GetHeight();
    }
    else if (renderPassInfo.depthStencilAttachment.has_value())
    {
        width = renderPassInfo.depthStencilAttachment.value().texture->GetWidth();
        height = renderPassInfo.depthStencilAttachment.value().texture->GetHeight();
    }
    else
    {
        Log::Fatal("OpenGL framebuffer has no attachments");
    }

    uint32 colorAttachmentIndex = 0;
    std::vector<GLenum> drawBuffers;

    for (auto &colotAttachmentInfo : renderPassInfo.colorAttachments)
    {
        auto colorAttachment = static_cast<OpenGLTextureBase *>(colotAttachmentInfo.texture);
        colorAttachments.push_back(colorAttachment);

        glNamedFramebufferTexture(handle, GL_COLOR_ATTACHMENT0 + colorAttachmentIndex, colorAttachment->GetHandle(), 0);

        drawBuffers.push_back(GL_COLOR_ATTACHMENT0 + colorAttachmentIndex);

        colorAttachmentIndex++;

    }
    if (renderPassInfo.depthStencilAttachment.has_value())
    {
        auto depthStencilAttachment = static_cast<OpenGLTextureBase *>(renderPassInfo.depthStencilAttachment.value().texture);

        this->depthStencilAttachment = depthStencilAttachment;

        GLenum attachmentType;
        switch (depthStencilAttachment->GetFormat())
        {
            case ImageFormat::DEPTH32F:
                attachmentType = GL_DEPTH_ATTACHMENT;
                break;
            case ImageFormat::DEPTH24STENCIL8:
                attachmentType = GL_DEPTH_STENCIL_ATTACHMENT;
                break;
            default: Log::Fatal("OpenGL depth attachment has an invalid format");
        }

        glNamedFramebufferTexture(handle, attachmentType, depthStencilAttachment->GetHandle(), 0);
    }

    if (!drawBuffers.empty())
    {
        glNamedFramebufferDrawBuffers(handle, drawBuffers.size(), drawBuffers.data());
    }
    else
    {
        glNamedFramebufferDrawBuffer(handle, GL_NONE);
        glNamedFramebufferReadBuffer(handle, GL_NONE);
    }

    auto status = glCheckNamedFramebufferStatus(handle, GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        const char* errorDesc = nullptr;
        switch (status)
        {
            case GL_FRAMEBUFFER_UNDEFINED: errorDesc = "GL_FRAMEBUFFER_UNDEFINED"; break;
            case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT: errorDesc = "GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT"; break;
            case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT: errorDesc = "GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT"; break;
            case GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER: errorDesc = "GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER"; break;
            case GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER: errorDesc = "GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER"; break;
            case GL_FRAMEBUFFER_UNSUPPORTED: errorDesc = "GL_FRAMEBUFFER_UNSUPPORTED"; break;
            case GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE: errorDesc = "GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE"; break;
            case GL_FRAMEBUFFER_INCOMPLETE_LAYER_TARGETS: errorDesc = "GL_FRAMEBUFFER_INCOMPLETE_LAYER_TARGETS"; break;
            default: errorDesc = "Unknown framebuffer error"; break;
        }
        glDeleteFramebuffers(1, &handle);
        handle = 0;
        Log::Fatal("{}", std::format(
            "OpenGL framebuffer is incomplete: {} ({}x{}, color attachments: {}, has depth: {})",
            errorDesc, width, height, colorAttachments.size(), depthStencilAttachment.has_value()));
    }
}

OpenGLFrameBuffer::~OpenGLFrameBuffer()
{
    if (handle != 0) glDeleteFramebuffers(1, &handle);
}

bool OpenGLFrameBuffer::Matches(const RHIRenderPassInfo &renderPassInfo)
{
    if (colorAttachments.size() != renderPassInfo.colorAttachments.size())
    {
        return false;
    }

    for (auto [index, colorAttachmentInfo] : std::views::enumerate(renderPassInfo.colorAttachments))
    {
        auto glTexture = static_cast<OpenGLTextureBase *>(colorAttachmentInfo.texture);

        if (glTexture != colorAttachments[index])
        {
            return false;
        }
    }

    if (renderPassInfo.depthStencilAttachment.has_value())
    {
        auto glTexture = static_cast<OpenGLTextureBase *>(renderPassInfo.depthStencilAttachment.value().texture);
        if (!depthStencilAttachment || glTexture != depthStencilAttachment.value())
        {
            return false;
        }
    }
    else if (depthStencilAttachment.has_value()) return false;

    return true;
}

bool OpenGLFrameBuffer::IsValid() const
{
    return handle != 0 && glCheckNamedFramebufferStatus(handle, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

bool OpenGLFrameBuffer::ContainTexture(OpenGLTextureBase *texture) const
{
    for (auto &colorAttachment : colorAttachments)
    {
        if (texture == colorAttachment) return true;
    }
    if (depthStencilAttachment.has_value())
    {
        if (texture == depthStencilAttachment.value()) return true;
    }
    return false;
}

OpenGLFrameBuffer *OpenGLFrameBufferManager::GetOrCreateFramebuffer(const OpenGLRenderTargetInfo &renderTargetInfo, const RHIRenderPassInfo &renderPassInfo)
{
    const auto &frameBufferHash = renderTargetInfo.key;

    auto FindFrameBufferInList = [&](FrameBufferList &list)
    {
        OpenGLFrameBuffer *result = nullptr;

        for (auto &frameBuffer : list)
        {
            if (frameBuffer->Matches(renderPassInfo))
            {
                result = frameBuffer.get();
                break;
            }
        }
        return result;
    };
    
    FrameBufferList *frameBufferList;
    if (frameBuffers.contains(frameBufferHash))
    {
        frameBufferList = &frameBuffers[frameBufferHash];
        auto result = FindFrameBufferInList(*frameBufferList);
        if (result)
        {
            return result;
        }
    }
    else 
    {
        frameBuffers[frameBufferHash] = std::vector<Scope<OpenGLFrameBuffer>>();
        frameBufferList = &frameBuffers[frameBufferHash];
    }
    
    auto newFrameBuffer = CreateScope<OpenGLFrameBuffer>(renderPassInfo);
    frameBufferList->push_back(MoveTemp(newFrameBuffer));

    return frameBufferList->back().get();
}

void OpenGLFrameBufferManager::OnDestroyTexture(OpenGLTextureBase *texture)
{
    for (auto &[hash, frameBufferList] : frameBuffers)
    {
        frameBufferList.erase(
            std::remove_if(frameBufferList.begin(), frameBufferList.end(), [texture](auto &fb) { return fb->ContainTexture(texture); }),
             frameBufferList.end());
    }
}

}
