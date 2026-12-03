#include "Function/RHI/Backends/OpenGL/OpenGLViewport.h"
#include "Function/RHI/RHICommandList.h"

namespace Zafkiel
{

OpenGLViewport::OpenGLViewport(OpenGLRHI &rhi, PlatformWindow *window)
    : platformWindow(window)
{
    RHITextureDesc backendTextureDesc
    {
        .width = window->GetWidth(),
        .height = window->GetHeight(),
        .format = ImageFormat::RGBA8,
        .usages = ImageUsageFlags::ColorAttachment,
        .initialState = RHITextureState::Undefined(),
    };
    backendTexture = CreateRef<OpenGLTexture>(rhi, backendTextureDesc);
    glCreateFramebuffers(1, &presentFramebuffer);
    UpdatePresentFramebuffer();
}

OpenGLViewport::~OpenGLViewport()
{
    if (presentFramebuffer != 0)
        glDeleteFramebuffers(1, &presentFramebuffer);
}

void OpenGLViewport::UpdatePresentFramebuffer()
{
    const auto *texture = static_cast<OpenGLTexture *>(backendTexture.get());
    glNamedFramebufferTexture(presentFramebuffer, GL_COLOR_ATTACHMENT0, texture->GetHandle(), 0);
    glNamedFramebufferReadBuffer(presentFramebuffer, GL_COLOR_ATTACHMENT0);
    const GLenum status = glCheckNamedFramebufferStatus(presentFramebuffer, GL_READ_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
        Log::Fatal("{}", std::format("OpenGL presentation framebuffer is incomplete: 0x{:x}", status));
}

void OpenGLViewport::Resize(uint32 width, uint32 height) 
{
    if (!width || !height || (width == backendTexture->GetWidth() && height == backendTexture->GetHeight())) return;
    auto desc = backendTexture->GetDesc();
    desc.width = width;
    desc.height = height;
    auto replacement = GlobalRHICmdList->CreateTexture(desc);
    GlobalRHICmdList->RetainForSubmission(backendTexture);
    backendTexture = MoveTemp(replacement);
    UpdatePresentFramebuffer();
}

}
