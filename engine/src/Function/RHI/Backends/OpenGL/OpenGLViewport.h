#pragma once
#include "Platform/PlatformWindow/PlatformWindow.h"
#include "Function/RHI/RHIResources.h"
#include "Function/RHI/Backends/OpenGL/OpenGLTexture.h"
#include <SDL3/SDL.h>

namespace Zafkiel
{

class OpenGLViewport : public RHIViewport
{
  public:
    OpenGLViewport(OpenGLRHI &rhi, PlatformWindow *window);
    ~OpenGLViewport();

    PlatformWindow *GetPlatformWindow() { return platformWindow; }

    virtual ImageFormat GetFormat() const override { return backendTexture->GetFormat(); }

    virtual RHITexture *GetBackendTexture() override { return backendTexture.get(); }

    virtual void Resize(uint32 width, uint32 height) override;

    GLuint GetPresentFramebuffer() const { return presentFramebuffer; }

  private:
    void UpdatePresentFramebuffer();

    Ref<RHITexture> backendTexture;

    PlatformWindow *platformWindow;
    GLuint presentFramebuffer = 0;
};

}
