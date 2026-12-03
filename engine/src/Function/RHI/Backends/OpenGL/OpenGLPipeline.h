#pragma once
#include "Function/RHI/RHIResources.h"
#include <glad/glad.h>

namespace Zafkiel
{

class OpenGLBuffer;
class OpenGLTextureBase;

GLenum PrimitiveTopologyToOpenGLType(PrimitiveTopology type);

GLenum CullModeToOpenGLType(CullMode mode);

GLenum FrontFaceToOpenGLType(FrontFace type);

GLenum PolygonModeToOpenGLType(PolygonMode mode);

struct OpenGLPendingPipelineResources
{
    std::unordered_map<uint32, OpenGLBuffer *> uniformBuffers;

    std::unordered_map<uint32, std::optional<uint32>> dynamicUniformBufferIndices;

    std::unordered_map<uint32, OpenGLTextureBase *> textures;

    std::unordered_map<uint32, OpenGLBuffer *> storageBuffers;

    std::unordered_map<uint32, OpenGLTextureBase *> storageTextures;
};

class OpenGLComputePipeline : public RHIComputePipeline
{
  public:
    explicit OpenGLComputePipeline(const RHIComputePipelineDesc &desc);
    ~OpenGLComputePipeline() override;

    void SetPendingResources();
    void SetUniformBuffer(const std::string &name, RHIBuffer *buffer) override;
    void SetStorageBuffer(const std::string &name, RHIBuffer *buffer) override;
    void SetTexture(const std::string &name, RHITexture *texture) override;
    void SetStorageTexture(const std::string &name, RHITexture *texture) override;
    void ClearResources() override { pendingResources = {}; }

    GLuint GetShaderProgram() const { return shaderProgram; }

  private:
    GLuint shaderProgram = 0;
    OpenGLPendingPipelineResources pendingResources;
};

class OpenGLGraphicsPipeline : public RHIGraphicsPipeline
{
  public:
    OpenGLGraphicsPipeline(const RHIGraphicsPipelineDesc &desc);

    virtual ~OpenGLGraphicsPipeline();

    void SetPendingResources();

    virtual void SetDynamicOffsetIndex(ShaderStage::Stage stage, const std::string &name, uint32 index) override;

    virtual void SetUniformBuffer(ShaderStage::Stage stage, const std::string &name, RHIBuffer *buffer) override;

    virtual void SetTexture(ShaderStage::Stage stage, const std::string &name, RHITexture *texture) override;

    virtual void ClearResources() override;

    GLuint GetShaderProgram() const { return shaderProgram; }

  private:
    GLuint shaderProgram;
  
    std::unordered_map<uint32, OpenGLPendingPipelineResources> pendingResources;
};

}
