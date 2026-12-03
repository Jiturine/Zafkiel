#include "Function/RHI/Backends/OpenGL/OpenGLPipeline.h"
#include "Function/RHI/RHICommandList.h"
#include "Function/RHI/Backends/OpenGL/OpenGLBuffer.h"
#include "Function/RHI/Backends/OpenGL/OpenGLShader.h"
#include "Function/RHI/Backends/OpenGL/OpenGLTexture.h"

namespace Zafkiel
{

GLenum PrimitiveTopologyToOpenGLType(PrimitiveTopology type)
{
    switch (type)
    {
        using enum PrimitiveTopology;
    case Points: return GL_POINTS;
    case Lines: return GL_LINES;
    case Triangles: return GL_TRIANGLES;
    case LineStrip: return GL_LINE_STRIP;
    case TriangleStrip: return GL_TRIANGLE_STRIP;
    case TriangleFan: return GL_TRIANGLE_FAN;
    default: { Log::Error("Unknown OpenGL primitive topology"); return GL_NONE; }
    }
}
GLenum CullModeToOpenGLType(CullMode mode)
{
    switch (mode)
    {
        using enum CullMode;
    case Front: return GL_FRONT;
    case Back: return GL_BACK;
    case FrontAndBack: return GL_FRONT_AND_BACK;
    default:
        return GL_NONE;
    }
}
GLenum FrontFaceToOpenGLType(FrontFace type)
{
    switch (type)
    {
        using enum FrontFace;
    case CounterClockWise: return GL_CCW;
    case ClockWise: return GL_CW;
    default:
        return GL_CCW;
    }
}
GLenum PolygonModeToOpenGLType(PolygonMode mode)
{
    switch (mode)
    {
        using enum PolygonMode;
    case Fill: return GL_FILL;
    case Wireframe: return GL_LINE;
    default: { Log::Error("Unsupported OpenGL polygon mode"); return GL_FILL; }
    }
}

OpenGLGraphicsPipeline::OpenGLGraphicsPipeline(const RHIGraphicsPipelineDesc &desc)
    : RHIGraphicsPipeline(desc)
{
    if (desc.shaders.size() <= ShaderStage::Fragment || !desc.shaders[ShaderStage::Vertex] ||
        !desc.shaders[ShaderStage::Fragment])
        Log::Fatal("OpenGL graphics pipeline requires vertex and fragment shaders");
    const size_t attachmentCount = desc.renderTargetDesc.colorAttachmentDescs.size() +
                                   (desc.renderTargetDesc.depthStencilAttachmentDesc ? 1 : 0);
    if (attachmentCount == 0 || attachmentCount > MaxRenderTargets)
        Log::Fatal("OpenGL graphics pipeline has an invalid attachment count");
    for (const auto &attachment : desc.renderTargetDesc.colorAttachmentDescs)
        if (attachment.sampleCount != 1)
            Log::Fatal("OpenGL multisampling is unavailable until the RHI exposes resolve operations");
    if (desc.renderTargetDesc.depthStencilAttachmentDesc &&
        desc.renderTargetDesc.depthStencilAttachmentDesc->sampleCount != 1)
        Log::Fatal("OpenGL multisampling is unavailable until the RHI exposes resolve operations");

    shaderProgram = glCreateProgram();
    if (shaderProgram == 0) Log::Fatal("Failed to create an OpenGL shader program");
    auto vertexShader = static_cast<OpenGLVertexShader *>(desc.shaders[ShaderStage::Vertex]);
    auto fragmentShader = static_cast<OpenGLFragmentShader *>(desc.shaders[ShaderStage::Fragment]);

    pendingResources[ShaderStage::Vertex] = OpenGLPendingPipelineResources();
    pendingResources[ShaderStage::Fragment] = OpenGLPendingPipelineResources();

    glAttachShader(shaderProgram, vertexShader->GetHandle());
    glAttachShader(shaderProgram, fragmentShader->GetHandle());

    glLinkProgram(shaderProgram);

    // 检查链接状态
    GLint linkStatus = 0;
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &linkStatus);
    if (linkStatus != GL_TRUE) 
    {
        std::string errorMessage = "Shader program linking failed (no error log available)";
        GLint logLength = 0;
        glGetProgramiv(shaderProgram, GL_INFO_LOG_LENGTH, &logLength);
        if (logLength > 0) 
        {
            std::vector<char> log(logLength);
            glGetProgramInfoLog(shaderProgram, logLength, nullptr, log.data());
            errorMessage = std::format("Shader program linking failed: {}", log.data());
        }
        glDeleteProgram(shaderProgram);
        shaderProgram = 0;
        Log::Fatal("{}", errorMessage);
    }
}

OpenGLGraphicsPipeline::~OpenGLGraphicsPipeline()
{
    if (shaderProgram != 0)
        glDeleteProgram(shaderProgram);
}

void OpenGLGraphicsPipeline::SetPendingResources()
{
    int alignment;
    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &alignment);

    for (auto &[stage, pendingResource] : pendingResources)
    {
        auto &SRT = desc.shaders[stage]->GetResourceTable();

        for (uint32 binding = 0; binding < SRT.resourceTypeInfos.size(); ++binding)
        {
            const auto &resource = SRT.resourceTypeInfos[binding];
            if (!resource.type) continue;
            if (resource.type->GetCategory() == ShaderReflection::ResourceTypeCategory::UniformBlock)
            {
                const auto found = pendingResource.uniformBuffers.find(binding);
                if (found == pendingResource.uniformBuffers.end() || !found->second)
                    Log::Fatal("{}", "Missing OpenGL uniform buffer binding: " + resource.name);
            }
            else if (resource.type->GetCategory() == ShaderReflection::ResourceTypeCategory::SampledImage)
            {
                const auto found = pendingResource.textures.find(binding);
                if (found == pendingResource.textures.end() || !found->second)
                    Log::Fatal("{}", "Missing OpenGL texture binding: " + resource.name);
            }
        }

        uint32 bindingBase = (stage == ShaderStage::Vertex) ? 0 :
                            (stage == ShaderStage::Fragment) ? 16 :
                            32;

        for (auto [binding, uniformBuffer] : pendingResource.uniformBuffers)
        {
            const uint32 bindingPoint = bindingBase + binding;
            GLint maxBindings = 0;
            glGetIntegerv(GL_MAX_UNIFORM_BUFFER_BINDINGS, &maxBindings);
            if (bindingPoint >= static_cast<uint32>(maxBindings))
                Log::Fatal("OpenGL uniform buffer binding exceeds GL_MAX_UNIFORM_BUFFER_BINDINGS");
            if (pendingResource.dynamicUniformBufferIndices.contains(binding))
            {
                auto uniformBlock = SRT.resourceTypeInfos[binding].type->As<ShaderReflection::UniformBlock>();
                uint32 stride = AlignUp(uniformBlock->GetSize(), alignment);
                uint32 index = pendingResource.dynamicUniformBufferIndices[binding].value();
                uint32 offset = stride * index;
                if (offset > uniformBuffer->GetSize() || uniformBlock->GetSize() > uniformBuffer->GetSize() - offset)
                    Log::Fatal("OpenGL dynamic uniform offset exceeds its buffer");

                glBindBufferRange(GL_UNIFORM_BUFFER, bindingPoint, uniformBuffer->GetHandle(), offset, uniformBlock->GetSize());
            }
            else
            {
                glBindBufferBase(GL_UNIFORM_BUFFER, bindingPoint, uniformBuffer->GetHandle());
            }
        }

        for (auto [binding, texture] : pendingResource.textures)
        {
            uint32 textureUnit = bindingBase + binding;
            GLint maxTextureUnits = 0;
            glGetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS, &maxTextureUnits);
            if (textureUnit >= static_cast<uint32>(maxTextureUnits))
                Log::Fatal("OpenGL texture binding exceeds GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS");
            GLuint handle = static_cast<OpenGLTextureBase*>(texture)->GetHandle();
            glBindTextureUnit(textureUnit, handle);
        }
    }
}

void OpenGLGraphicsPipeline::SetDynamicOffsetIndex(ShaderStage::Stage stage, const std::string &name, uint32 index) 
{
    auto &SRT = desc.shaders[stage]->GetResourceTable();
    const auto found = SRT.resourceNameToBinding.find(name);
    if (found == SRT.resourceNameToBinding.end()) Log::Fatal("{}", "Unknown OpenGL shader resource: " + name);
    const uint32 binding = found->second;
    if (SRT.resourceTypeInfos.at(binding).type->GetCategory() != ShaderReflection::ResourceTypeCategory::UniformBlock)
        Log::Fatal("Dynamic offsets can only target OpenGL uniform buffers");

    pendingResources[stage].dynamicUniformBufferIndices[binding] = index;
}

void OpenGLGraphicsPipeline::SetUniformBuffer(ShaderStage::Stage stage, const std::string &name, RHIBuffer *buffer)
{
    GlobalRHICmdList->RetainForSubmission(buffer);
    if (!buffer) Log::Fatal("Cannot bind a null OpenGL uniform buffer");
    if (!EnumHasAnyFlags(buffer->GetDesc().usages, BufferUsageFlags::UniformBuffer))
        Log::Fatal("OpenGL shader uniform binding requires a uniform buffer");
    auto &SRT = desc.shaders[stage]->GetResourceTable();
    const auto found = SRT.resourceNameToBinding.find(name);
    if (found == SRT.resourceNameToBinding.end()) Log::Fatal("{}", "Unknown OpenGL shader resource: " + name);
    const uint32 binding = found->second;
    if (SRT.resourceTypeInfos.at(binding).type->GetCategory() != ShaderReflection::ResourceTypeCategory::UniformBlock)
        Log::Fatal("{}", "Shader resource is not an OpenGL uniform buffer: " + name);

    pendingResources[stage].uniformBuffers[binding] = static_cast<OpenGLBuffer *>(buffer);
}

void OpenGLGraphicsPipeline::SetTexture(ShaderStage::Stage stage, const std::string &name, RHITexture *texture) 
{
    GlobalRHICmdList->RetainForSubmission(texture);
    if (!texture) Log::Fatal("Cannot bind a null OpenGL texture");
    if (!EnumHasAnyFlags(texture->GetDesc().usages, ImageUsageFlags::Sampled))
        Log::Fatal("OpenGL shader texture binding requires a sampled texture");
    auto &SRT = desc.shaders[stage]->GetResourceTable();
    const auto found = SRT.resourceNameToBinding.find(name);
    if (found == SRT.resourceNameToBinding.end()) Log::Fatal("{}", "Unknown OpenGL shader resource: " + name);
    const uint32 binding = found->second;
    if (SRT.resourceTypeInfos.at(binding).type->GetCategory() != ShaderReflection::ResourceTypeCategory::SampledImage)
        Log::Fatal("{}", "Shader resource is not an OpenGL sampled image: " + name);
    ValidateSampledTextureBinding(SRT.resourceTypeInfos.at(binding).type, texture);

    pendingResources[stage].textures[binding] = static_cast<OpenGLTextureBase *>(texture);
}

void OpenGLGraphicsPipeline::ClearResources() 
{
    for (auto &[stage, resources] : pendingResources)
        resources = {};
}

namespace
{
uint32 ResolveComputeBinding(const RHIComputePipelineDesc &desc, const std::string &name,
                             ShaderReflection::ResourceTypeCategory category)
{
    if (!desc.shader) Log::Fatal("OpenGL compute pipeline has no shader");
    const auto &table = desc.shader->GetResourceTable();
    const auto found = table.resourceNameToBinding.find(name);
    if (found == table.resourceNameToBinding.end())
        Log::Fatal("{}", "Unknown OpenGL compute resource: " + name);
    const uint32 binding = found->second;
    if (table.resourceTypeInfos.at(binding).type->GetCategory() != category)
        Log::Fatal("{}", "OpenGL compute resource has an incompatible type: " + name);
    return binding;
}

GLenum StorageImageAccess(ShaderReflection::ResourceAccess access)
{
    using enum ShaderReflection::ResourceAccess;
    if (access == ReadOnly) return GL_READ_ONLY;
    if (access == WriteOnly) return GL_WRITE_ONLY;
    return GL_READ_WRITE;
}
}

OpenGLComputePipeline::OpenGLComputePipeline(const RHIComputePipelineDesc &desc)
    : RHIComputePipeline(desc)
{
    if (!desc.shader) Log::Fatal("OpenGL compute pipeline requires a compute shader");
    shaderProgram = glCreateProgram();
    if (shaderProgram == 0) Log::Fatal("Failed to create an OpenGL compute program");
    glAttachShader(shaderProgram, static_cast<OpenGLComputeShader *>(desc.shader)->GetHandle());
    glLinkProgram(shaderProgram);
    GLint linked = GL_FALSE;
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE)
    {
        GLint length = 0;
        glGetProgramiv(shaderProgram, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(std::max(length, 1));
        glGetProgramInfoLog(shaderProgram, length, nullptr, log.data());
        glDeleteProgram(shaderProgram);
        shaderProgram = 0;
        Log::Fatal("{}", std::format("OpenGL compute program linking failed: {}", log.data()));
    }
}

OpenGLComputePipeline::~OpenGLComputePipeline()
{
    if (shaderProgram != 0) glDeleteProgram(shaderProgram);
}

void OpenGLComputePipeline::SetUniformBuffer(const std::string &name, RHIBuffer *buffer)
{
    GlobalRHICmdList->RetainForSubmission(buffer);
    if (!buffer || !EnumHasAnyFlags(buffer->GetDesc().usages, BufferUsageFlags::UniformBuffer))
        Log::Fatal("OpenGL compute uniform binding requires a uniform buffer");
    pendingResources.uniformBuffers[ResolveComputeBinding(
        desc, name, ShaderReflection::ResourceTypeCategory::UniformBlock)] = static_cast<OpenGLBuffer *>(buffer);
}

void OpenGLComputePipeline::SetStorageBuffer(const std::string &name, RHIBuffer *buffer)
{
    GlobalRHICmdList->RetainForSubmission(buffer);
    if (!buffer || !EnumHasAnyFlags(buffer->GetDesc().usages, BufferUsageFlags::StorageBuffer))
        Log::Fatal("OpenGL compute storage binding requires a storage buffer");
    pendingResources.storageBuffers[ResolveComputeBinding(
        desc, name, ShaderReflection::ResourceTypeCategory::StorageBuffer)] = static_cast<OpenGLBuffer *>(buffer);
}

void OpenGLComputePipeline::SetTexture(const std::string &name, RHITexture *texture)
{
    GlobalRHICmdList->RetainForSubmission(texture);
    if (!texture || !EnumHasAnyFlags(texture->GetDesc().usages, ImageUsageFlags::Sampled))
        Log::Fatal("OpenGL compute texture binding requires a sampled texture");
    const auto binding = ResolveComputeBinding(desc, name, ShaderReflection::ResourceTypeCategory::SampledImage);
    ValidateSampledTextureBinding(desc.shader->GetResourceTable().resourceTypeInfos.at(binding).type, texture);
    pendingResources.textures[binding] = static_cast<OpenGLTextureBase *>(texture);
}

void OpenGLComputePipeline::SetStorageTexture(const std::string &name, RHITexture *texture)
{
    GlobalRHICmdList->RetainForSubmission(texture);
    if (!texture || !EnumHasAnyFlags(texture->GetDesc().usages, ImageUsageFlags::Storage))
        Log::Fatal("OpenGL compute storage-image binding requires a storage texture");
    pendingResources.storageTextures[ResolveComputeBinding(
        desc, name, ShaderReflection::ResourceTypeCategory::StorageImage)] = static_cast<OpenGLTextureBase *>(texture);
}

void OpenGLComputePipeline::SetPendingResources()
{
    const auto &table = desc.shader->GetResourceTable();
    for (uint32 binding = 0; binding < table.resourceTypeInfos.size(); ++binding)
    {
        const auto category = table.resourceTypeInfos[binding].type->GetCategory();
        const bool missing =
            (category == ShaderReflection::ResourceTypeCategory::UniformBlock && !pendingResources.uniformBuffers.contains(binding)) ||
            (category == ShaderReflection::ResourceTypeCategory::SampledImage && !pendingResources.textures.contains(binding)) ||
            (category == ShaderReflection::ResourceTypeCategory::StorageBuffer && !pendingResources.storageBuffers.contains(binding)) ||
            (category == ShaderReflection::ResourceTypeCategory::StorageImage && !pendingResources.storageTextures.contains(binding));
        if (missing) Log::Fatal("{}", "Missing OpenGL compute resource: " + table.resourceTypeInfos[binding].name);
    }

    for (const auto &[binding, buffer] : pendingResources.uniformBuffers)
        glBindBufferBase(GL_UNIFORM_BUFFER, binding, buffer->GetHandle());
    for (const auto &[binding, buffer] : pendingResources.storageBuffers)
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding, buffer->GetHandle());
    for (const auto &[binding, texture] : pendingResources.textures)
        glBindTextureUnit(binding, texture->GetHandle());
    for (const auto &[binding, texture] : pendingResources.storageTextures)
    {
        const auto *resource = table.resourceTypeInfos[binding].type->As<ShaderReflection::StorageImage>();
        glBindImageTexture(binding, texture->GetHandle(), 0, GL_FALSE, 0,
                           StorageImageAccess(resource->GetAccess()),
                           ImageFormatToOpenGLType(texture->GetFormat()).internalFormat);
    }
}

}
