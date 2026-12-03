#pragma once
#include "Function/RHI/RHIResources.h"
#include <glad/glad.h>

namespace Zafkiel
{

struct OpenGLImageFormat
{
    GLenum internalFormat;
    GLenum dataFormat;
    GLenum dataType;
};

OpenGLImageFormat ImageFormatToOpenGLType(ImageFormat format);

class OpenGLRHI;
  
// 纹理存储和纹理视图都是可以绑定的 OpenGL 纹理对象。
class OpenGLTextureBase : public RHITexture
{
  public:
    ~OpenGLTextureBase() override;
    GLuint GetHandle() const { return handle; }

  protected:
    OpenGLTextureBase(OpenGLRHI &rhi, const RHITextureDesc &desc)
        : RHITexture(desc), rhi(rhi) {}
    OpenGLRHI &rhi;
    GLuint handle = 0;
};

// 分配不可变纹理存储；默认视图覆盖全部子资源。
class OpenGLTexture final : public OpenGLTextureBase
{
  public:
    OpenGLTexture(OpenGLRHI &rhi, const RHITextureDesc &desc, Buffer data = nullptr);
};

// 只创建 GL 纹理对象名称，实际存储与所属根纹理共享。
class OpenGLTextureView final : public OpenGLTextureBase
{
  public:
    OpenGLTextureView(OpenGLRHI &rhi, OpenGLTextureBase *owner, const RHITextureViewDesc &desc);
    RHITexture *GetOwnerTexture() override { return owner->GetOwnerTexture(); }
    RHITextureSubresourceRange GetSubresourceRange() const override { return subresources; }

  private:
    Ref<OpenGLTextureBase> owner;
    RHITextureSubresourceRange subresources;
};

}
