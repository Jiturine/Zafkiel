#include "Function/RHI/Backends/OpenGL/OpenGLTexture.h"
#include "Function/RHI/Backends/OpenGL/OpenGLRHI.h"
#include <glad/glad.h>

namespace Zafkiel
{
namespace
{
GLenum TextureTarget(TextureDimension dimension, uint32 layers)
{
    switch (dimension)
    {
    case TextureDimension::Texture2D: return GL_TEXTURE_2D;
    case TextureDimension::Texture2DArray: return GL_TEXTURE_2D_ARRAY;
    case TextureDimension::TextureCube: return layers == 6 ? GL_TEXTURE_CUBE_MAP : GL_TEXTURE_CUBE_MAP_ARRAY;
    }
    Log::Fatal("Unsupported OpenGL texture dimension");
}

RHITextureDesc MakeViewDesc(OpenGLTextureBase *owner, const RHITextureViewDesc &view)
{
    if (!owner) Log::Fatal("OpenGL texture view requires an owner");
    return ResolveTextureViewDesc(owner->GetDesc(), view);
}
}

OpenGLImageFormat ImageFormatToOpenGLType(ImageFormat format)
{
    switch (format)
    {
        using enum ImageFormat;
    case R8: return {GL_R8, GL_RED, GL_UNSIGNED_BYTE};
    case RG8: return {GL_RG8, GL_RG, GL_UNSIGNED_BYTE};
    case RGB8: return {GL_RGB8, GL_RGB, GL_UNSIGNED_BYTE};
    case RGBA8: return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE};
    case BGR8: return {GL_RGB8, GL_BGR, GL_UNSIGNED_BYTE};
    case BGRA8: return {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE};
    case R8_sRGB:
    case RG8_sRGB:
        Log::Fatal("Core OpenGL has no one- or two-channel sRGB texture format");
    case RGB8_sRGB: return {GL_SRGB8, GL_RGB, GL_UNSIGNED_BYTE};
    case RGBA8_sRGB: return {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE};
    case BGR8_sRGB: return {GL_SRGB8, GL_BGR, GL_UNSIGNED_BYTE};
    case BGRA8_sRGB: return {GL_SRGB8_ALPHA8, GL_BGRA, GL_UNSIGNED_BYTE};
    case RGB16F: return {GL_RGB16F, GL_RGB, GL_HALF_FLOAT};
    case RGB32F: return {GL_RGB32F, GL_RGB, GL_FLOAT};
    case RGBA16F: return {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT};
    case RGBA32F: return {GL_RGBA32F, GL_RGBA, GL_FLOAT};
    case R32UI: return {GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT};
    case R32F: return {GL_R32F, GL_RED, GL_FLOAT};
    case DEPTH24STENCIL8: return {GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8};
    case DEPTH32F: return {GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT}; // TODO: 确认正确
    default: { Log::Error("Unsupported OpenGL image format"); return {}; }
    }
};

GLenum TextureWrapToOpenGLType(TextureWrap wrap)
{
    switch (wrap)
    {
        using enum TextureWrap;
    case Clamp: return GL_CLAMP_TO_EDGE;
    case Repeat: return GL_REPEAT;
    default: { Log::Error("Unsupported OpenGL texture wrap mode"); return GL_REPEAT; }
    }
}
GLenum FilterTypeToOpenGLType(TextureFilter filter)
{
    switch (filter)
    {
        using enum TextureFilter;
    case Nearest: return GL_NEAREST;
    case Linear: return GL_LINEAR;
    default: { Log::Error("Unsupported OpenGL texture filter"); return GL_NEAREST; }
    }
}

OpenGLTexture::OpenGLTexture(OpenGLRHI &rhi, const RHITextureDesc &desc, Buffer data)
    : OpenGLTextureBase(rhi, desc)
{
	if (desc.sampleCount != 1)
        Log::Fatal("Multisampled OpenGL textures require an explicit resolve path, which this RHI does not expose");

	GLint maxTextureSize = 0;
	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
    if (desc.width > static_cast<uint32>(maxTextureSize) || desc.height > static_cast<uint32>(maxTextureSize))
        Log::Fatal("OpenGL texture dimensions exceed GL_MAX_TEXTURE_SIZE");
    GLint maxArrayLayers = 0;
    glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &maxArrayLayers);
    if (desc.arrayLayers > static_cast<uint32>(maxArrayLayers))
        Log::Fatal("OpenGL texture layer count exceeds GL_MAX_ARRAY_TEXTURE_LAYERS");

	glCreateTextures(TextureTarget(desc.dimension, desc.arrayLayers), 1, &handle);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    OpenGLImageFormat format = ImageFormatToOpenGLType(desc.format);
    if (desc.dimension != TextureDimension::Texture2DArray &&
        !(desc.dimension == TextureDimension::TextureCube && desc.arrayLayers > 6))
        glTextureStorage2D(handle, desc.mipLevels, format.internalFormat, desc.width, desc.height);
    else
        glTextureStorage3D(handle, desc.mipLevels, format.internalFormat,
                           desc.width, desc.height, desc.arrayLayers);

    GLenum wrap = TextureWrapToOpenGLType(desc.wrap);
    GLenum filter = FilterTypeToOpenGLType(desc.filter);
    const GLenum minFilter = desc.mipLevels > 1
        ? (desc.filter == TextureFilter::Nearest ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR)
        : filter;

    glTextureParameteri(handle, GL_TEXTURE_MIN_FILTER, minFilter);
    glTextureParameteri(handle, GL_TEXTURE_MAG_FILTER, filter);

    glTextureParameteri(handle, GL_TEXTURE_WRAP_S, wrap);
    glTextureParameteri(handle, GL_TEXTURE_WRAP_T, wrap);
    glTextureParameteri(handle, GL_TEXTURE_MAX_LEVEL, desc.mipLevels - 1);

    if (data)
    {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (desc.dimension == TextureDimension::Texture2D)
            glTextureSubImage2D(handle, 0, 0, 0, desc.width, desc.height,
                                format.dataFormat, format.dataType, data.Data<void>());
        else
            glTextureSubImage3D(handle, 0, 0, 0, 0, desc.width, desc.height, 1,
                                format.dataFormat, format.dataType, data.Data<void>());
    }
}

OpenGLTextureView::OpenGLTextureView(OpenGLRHI &rhi, OpenGLTextureBase *ownerTexture,
                             const RHITextureViewDesc &viewDesc)
    : OpenGLTextureBase(rhi, MakeViewDesc(ownerTexture, viewDesc)), owner(ownerTexture),
      subresources(ResolveTextureSubresourceRange(ownerTexture->GetDesc(), viewDesc))
{
    glGenTextures(1, &handle);
    const OpenGLImageFormat format = ImageFormatToOpenGLType(desc.format);
    subresources.mipLevelCount = desc.mipLevels;
    subresources.arrayLayerCount = desc.arrayLayers;
    glTextureView(handle, TextureTarget(desc.dimension, desc.arrayLayers), ownerTexture->GetHandle(), format.internalFormat,
                  subresources.baseMipLevel, desc.mipLevels,
                  subresources.baseArrayLayer, desc.arrayLayers);
    const GLenum filter = FilterTypeToOpenGLType(desc.filter);
    const GLenum minFilter = desc.mipLevels > 1
        ? (desc.filter == TextureFilter::Nearest ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR)
        : filter;
    glTextureParameteri(handle, GL_TEXTURE_MIN_FILTER, minFilter);
    glTextureParameteri(handle, GL_TEXTURE_MAG_FILTER, filter);
    glTextureParameteri(handle, GL_TEXTURE_WRAP_S, TextureWrapToOpenGLType(desc.wrap));
    glTextureParameteri(handle, GL_TEXTURE_WRAP_T, TextureWrapToOpenGLType(desc.wrap));
    glTextureParameteri(handle, GL_TEXTURE_MAX_LEVEL, desc.mipLevels - 1);
}

OpenGLTextureBase::~OpenGLTextureBase()
{
    rhi.GetFrameBufferManager().OnDestroyTexture(this);
    glDeleteTextures(1, &handle);
}

}
