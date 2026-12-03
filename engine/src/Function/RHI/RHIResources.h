#pragma once
#include "Function/RHI/ShaderReflection.h"
#include "Core/Base/ImageFormat.h"

namespace Zafkiel 
{

using RHISubmissionId = uint64;

struct RHISubmitResult
{
    RHISubmissionId submission = 0;
};

class RHICommandList;

enum class RHIResourceType
{
    Buffer,
    Texture,
    GraphicsPipeline,
    ComputePipeline,
    VertexShader,
    FragmentShader,
    GeometryShader,
    ComputeShader,
    Viewport,
};

class RHIResource : public RefCounted
{
  protected:
    RHIResource(RHIResourceType type) : resourceType(type) {}
    RHIResourceType resourceType;
};

enum class BufferUsageFlags
{
    None = 0,

    VertexBuffer = 1 << 0,

    IndexBuffer = 1 << 1,

    UniformBuffer = 1 << 2,

    Static = 1 << 3,

    Dynamic = 1 << 4,

    CPUAccessible = 1 << 5,

    StorageBuffer = 1 << 6,

    IndirectBuffer = 1 << 7,

    CopySource = 1 << 8,

    CopyDestination = 1 << 9,
};
ENUM_CLASS_FLAGS(BufferUsageFlags)

struct VertexBufferElementLayout
{
    std::string name;
    uint32 location;
    uint32 size;
    uint32 offset;
    ShaderFundamentalType type;
};

struct VertexBufferLayout
{
    std::vector<VertexBufferElementLayout> elements;
    uint32 stride;
};

struct RHIBufferDesc
{
    uint32 size;
    BufferUsageFlags usages;
};

class RHIBuffer : public RHIResource
{
  public:
    RHIBuffer(const RHIBufferDesc &desc);
    
    virtual ~RHIBuffer() = default;

    uint32 GetSize() const { return desc.size; }

    const RHIBufferDesc &GetDesc() const { return desc; }
   
  protected:
    RHIBufferDesc desc;
};

enum class ImageUsageFlags
{
    None = 0,

    Upload = 1 << 0, // 上传图像数据

    Sampled = 1 << 1,

    ColorAttachment = 1 << 2,

    DepthAttachment = 1 << 3,

    Storage = 1 << 4,

    CopySource = 1 << 5,

    CopyDestination = 1 << 6,
};
ENUM_CLASS_FLAGS(ImageUsageFlags)

enum class RHIPipelineStage : uint32
{
    None = 0,
    TopOfPipeline = 1 << 0,
    DrawIndirect = 1 << 1,
    VertexInput = 1 << 2,
    VertexShader = 1 << 3,
    FragmentShader = 1 << 4,
    EarlyFragmentTests = 1 << 5,
    LateFragmentTests = 1 << 6,
    ColorAttachmentOutput = 1 << 7,
    ComputeShader = 1 << 8,
    Transfer = 1 << 9,
    BottomOfPipeline = 1 << 10,
    Host = 1 << 11,
    AllGraphics = 1 << 12,
    AllCommands = 1 << 13,
};
ENUM_CLASS_FLAGS(RHIPipelineStage)

enum class RHIAccessFlags : uint32
{
    None = 0,
    IndirectCommandRead = 1 << 0,
    IndexRead = 1 << 1,
    VertexAttributeRead = 1 << 2,
    UniformRead = 1 << 3,
    ShaderRead = 1 << 4,
    ShaderWrite = 1 << 5,
    ColorAttachmentRead = 1 << 6,
    ColorAttachmentWrite = 1 << 7,
    DepthStencilAttachmentRead = 1 << 8,
    DepthStencilAttachmentWrite = 1 << 9,
    TransferRead = 1 << 10,
    TransferWrite = 1 << 11,
    HostRead = 1 << 12,
    HostWrite = 1 << 13,
    MemoryRead = 1 << 14,
    MemoryWrite = 1 << 15,
};
ENUM_CLASS_FLAGS(RHIAccessFlags)

[[nodiscard]] constexpr bool IsReadAccess(RHIAccessFlags access)
{
    constexpr RHIAccessFlags readAccesses =
        RHIAccessFlags::IndirectCommandRead |
        RHIAccessFlags::IndexRead |
        RHIAccessFlags::VertexAttributeRead |
        RHIAccessFlags::UniformRead |
        RHIAccessFlags::ShaderRead |
        RHIAccessFlags::ColorAttachmentRead |
        RHIAccessFlags::DepthStencilAttachmentRead |
        RHIAccessFlags::TransferRead |
        RHIAccessFlags::HostRead |
        RHIAccessFlags::MemoryRead;
    return EnumHasAnyFlags(access, readAccesses);
}

[[nodiscard]] constexpr bool IsWriteAccess(RHIAccessFlags access)
{
    constexpr RHIAccessFlags writeAccesses =
        RHIAccessFlags::ShaderWrite |
        RHIAccessFlags::ColorAttachmentWrite |
        RHIAccessFlags::DepthStencilAttachmentWrite |
        RHIAccessFlags::TransferWrite |
        RHIAccessFlags::HostWrite |
        RHIAccessFlags::MemoryWrite;
    return EnumHasAnyFlags(access, writeAccesses);
}

enum class ImageLayout
{
    Undefined = 0,
    General,
    ShaderReadOnly,
    ColorAttachment,
    DepthStencilReadOnly,
    DepthAttachment,
    DepthStencilAttachment,
    TransferSource,
    TransferDestination,
    PresentSrc
};

struct RHIResourceState
{
    RHIPipelineStage stages = RHIPipelineStage::None;
    RHIAccessFlags access = RHIAccessFlags::None;

    [[nodiscard]] bool operator==(const RHIResourceState &) const = default;

    static constexpr RHIResourceState TransferSource()
    {
        return {RHIPipelineStage::Transfer, RHIAccessFlags::TransferRead};
    }

    static constexpr RHIResourceState TransferDestination()
    {
        return {RHIPipelineStage::Transfer, RHIAccessFlags::TransferWrite};
    }

    static constexpr RHIResourceState HostRead()
    {
        return {RHIPipelineStage::Host, RHIAccessFlags::HostRead};
    }

    static constexpr RHIResourceState HostWrite()
    {
        return {RHIPipelineStage::Host, RHIAccessFlags::HostWrite};
    }
};

struct RHITextureState : RHIResourceState
{
    ImageLayout layout = ImageLayout::Undefined;

    [[nodiscard]] bool operator==(const RHITextureState &) const = default;

    static constexpr RHITextureState Undefined()
    {
        return {{RHIPipelineStage::TopOfPipeline, RHIAccessFlags::None}, ImageLayout::Undefined};
    }

    static constexpr RHITextureState ShaderReadGraphics()
    {
        return {{RHIPipelineStage::VertexShader | RHIPipelineStage::FragmentShader, RHIAccessFlags::ShaderRead}, ImageLayout::ShaderReadOnly};
    }

    static constexpr RHITextureState ShaderReadCompute()
    {
        return {{RHIPipelineStage::ComputeShader, RHIAccessFlags::ShaderRead}, ImageLayout::ShaderReadOnly};
    }

    static constexpr RHITextureState ShaderReadWrite(RHIPipelineStage stages)
    {
        return {{stages, RHIAccessFlags::ShaderRead | RHIAccessFlags::ShaderWrite}, ImageLayout::General};
    }

    static constexpr RHITextureState ColorAttachmentWrite()
    {
        return {{RHIPipelineStage::ColorAttachmentOutput, RHIAccessFlags::ColorAttachmentWrite}, ImageLayout::ColorAttachment};
    }

    static constexpr RHITextureState DepthStencilWrite()
    {
        return {{RHIPipelineStage::EarlyFragmentTests | RHIPipelineStage::LateFragmentTests,
                 RHIAccessFlags::DepthStencilAttachmentRead | RHIAccessFlags::DepthStencilAttachmentWrite},
                ImageLayout::DepthStencilAttachment};
    }

    static constexpr RHITextureState DepthStencilRead()
    {
        return {{RHIPipelineStage::EarlyFragmentTests | RHIPipelineStage::LateFragmentTests,
                 RHIAccessFlags::DepthStencilAttachmentRead},
                ImageLayout::DepthStencilReadOnly};
    }

    static constexpr RHITextureState TransferSource()
    {
        return {{RHIPipelineStage::Transfer, RHIAccessFlags::TransferRead}, ImageLayout::TransferSource};
    }

    static constexpr RHITextureState TransferDestination()
    {
        return {{RHIPipelineStage::Transfer, RHIAccessFlags::TransferWrite}, ImageLayout::TransferDestination};
    }

    static constexpr RHITextureState Present()
    {
        return {{RHIPipelineStage::BottomOfPipeline, RHIAccessFlags::None}, ImageLayout::PresentSrc};
    }
};

struct RHITextureSubresourceRange
{
    static constexpr uint32 AllRemaining = std::numeric_limits<uint32>::max();

    uint32 baseMipLevel = 0;
    uint32 mipLevelCount = AllRemaining;
    uint32 baseArrayLayer = 0;
    uint32 arrayLayerCount = AllRemaining;
};

enum class TextureWrap
{
    None = 0,
    Repeat,
    Clamp
};

enum class TextureFilter
{
    None = 0,
    Nearest,
    Linear
};

enum class TextureDimension : uint8
{
    Texture2D,
    Texture2DArray,
    TextureCube,
};

struct RHITextureDesc
{
    uint32 width = 1;
    uint32 height = 1;
    ImageFormat format;
    ImageUsageFlags usages;
    RHITextureState initialState = RHITextureState::Undefined();
    TextureWrap wrap = TextureWrap::Repeat;
    TextureFilter filter = TextureFilter::Nearest;
    uint32 sampleCount = 1;
    uint32 mipLevels = 1;
    uint32 arrayLayers = 1;
    TextureDimension dimension = TextureDimension::Texture2D;
};

struct RHITextureViewDesc
{
    TextureDimension dimension = TextureDimension::Texture2D;
    RHITextureSubresourceRange subresources;
};

RHITextureSubresourceRange ResolveTextureSubresourceRange(
    const RHITextureDesc &textureDesc, const RHITextureViewDesc &viewDesc);

RHITextureDesc ResolveTextureViewDesc(
    const RHITextureDesc &textureDesc, const RHITextureViewDesc &viewDesc);

struct RHITextureUpdateRegion
{
    uint32 x = 0;
    uint32 y = 0;
    uint32 width = 0;
    uint32 height = 0;
};

// 描述从纹理拷贝到缓冲区的紧密排列区域。坐标直接对应纹素：
// y = 0 就是归一化纹理坐标 v = 0 采样到的那一行。
// 显示时所需的 Y 轴翻转由显示纹理的调用方负责。
// 缓冲区偏移以字节为单位，每行恰好包含 width 个纹素，不附加行间填充。
struct RHITextureToBufferCopyRegion
{
    uint32 textureX = 0;
    uint32 textureY = 0;
    uint32 width = 0;
    uint32 height = 0;
    uint32 bufferOffset = 0;
};

class RHITexture : public RHIResource
{
  public:
    virtual ~RHITexture() = default;

    RHITexture(const RHITextureDesc &desc)
        : RHIResource(RHIResourceType::Texture), desc(desc) {}

    ImageFormat GetFormat() const { return desc.format; }

    uint32 GetSampleCount() const { return desc.sampleCount; }

    uint32 GetWidth() const { return desc.width; }

    uint32 GetHeight() const { return desc.height; }

    const RHITextureDesc &GetDesc() const { return desc; } 

    virtual RHITexture *GetOwnerTexture() { return this; }

    virtual RHITextureSubresourceRange GetSubresourceRange() const
    {
        return {0, desc.mipLevels, 0, desc.arrayLayers};
    }
  
  protected:
    RHITextureDesc desc;
};

struct RHITextureBarrier
{
    RHITexture *texture = nullptr;
    RHITextureState before;
    RHITextureState after;
    RHITextureSubresourceRange subresources;
};

void ValidateSampledTextureBinding(const ShaderReflection::ResourceType *resource, const RHITexture *texture);

struct RHIBufferBarrier
{
    RHIBuffer *buffer = nullptr;
    RHIResourceState before;
    RHIResourceState after;
};

enum class ShaderType : uint8
{
    Vertex,
    Fragment,
    Geometry,
    Compute,
};

namespace ShaderStage
{
enum Stage 
{
    Vertex = 0,
    Fragment = 1,
    Geometry = 2,
    Compute = 3,
};
}

constexpr uint32 MaxShaderStages = 4;

struct ResourceTypeInfo
{
    std::string name;
    const ShaderReflection::ResourceType *type;
};

struct ShaderResourceTable
{
    uint32 bufferCount = 0;
    uint32 imageCount = 0;
    std::vector<ResourceTypeInfo> resourceTypeInfos;
    std::unordered_map<std::string, uint32> resourceNameToBinding;
    std::unordered_map<std::string, Scope<ShaderReflection::DataType>> customDataTypes;
    std::unordered_map<std::string, Scope<ShaderReflection::ResourceType>> customResourceTypes;
    std::vector<std::string> staticUniformBuffers;

    ShaderResourceTable(const ShaderResourceTable&) = delete;
    ShaderResourceTable& operator=(const ShaderResourceTable&) = delete;

    ShaderResourceTable() = default;
    ShaderResourceTable(ShaderResourceTable&&) = default;
    ShaderResourceTable& operator=(ShaderResourceTable&&) = default;

    ShaderReflection::ResourceType *GetResourceType(const std::string &name) 
    {
        return customResourceTypes.at(name).get();
    }
};

class RHIShader : public RHIResource
{
  public:
    explicit RHIShader(RHIResourceType resourceType, ShaderType shaderType, Scope<ShaderResourceTable> SRT)
        : RHIResource(resourceType), shaderType(shaderType), shaderResourceTable(MoveTemp(SRT)) {}

    virtual ~RHIShader() = default;

    ShaderType GetShaderType() const { return shaderType; }

    ShaderStage::Stage GetShaderStage() const 
    {
        if (shaderType == ShaderType::Vertex) return ShaderStage::Vertex;
        if (shaderType == ShaderType::Fragment) return ShaderStage::Fragment;
        if (shaderType == ShaderType::Geometry) return ShaderStage::Geometry;
        return ShaderStage::Compute;
    }

    ShaderResourceTable &GetResourceTable() { return *shaderResourceTable.get(); }

  protected:
    ShaderType shaderType;
    Scope<ShaderResourceTable> shaderResourceTable;
};

class RHIGraphicsShader : public RHIShader
{
  public:
    explicit RHIGraphicsShader(RHIResourceType resourceType, ShaderType shaderType, Scope<ShaderResourceTable> SRT)
        : RHIShader(resourceType, shaderType, MoveTemp(SRT)) {}
    
    virtual ~RHIGraphicsShader() = default;
};

struct ShaderVertexInput
{
    struct InputLayout
    {
        std::string name;
        uint32 location;
        uint32 size;
        uint32 offset;
        ShaderFundamentalType type;
    };
    std::vector<InputLayout> inputs;
    uint32 stride;
};

class RHIVertexShader : public RHIGraphicsShader
{
  public:
    RHIVertexShader(Scope<ShaderResourceTable> SRT)
        : RHIGraphicsShader(RHIResourceType::VertexShader, ShaderType::Vertex, MoveTemp(SRT)) {}
    
    virtual ~RHIVertexShader() = default;

    ShaderVertexInput &GetVertexInput() { return vertexInput; }

  protected:
    ShaderVertexInput vertexInput;
};

class RHIFragmentShader : public RHIGraphicsShader
{
  public:
    RHIFragmentShader(Scope<ShaderResourceTable> SRT) 
        : RHIGraphicsShader(RHIResourceType::FragmentShader, ShaderType::Fragment, MoveTemp(SRT)) {}
    
    virtual ~RHIFragmentShader() = default;
};

class RHIGeometryShader : public RHIGraphicsShader
{
  public:
    RHIGeometryShader(Scope<ShaderResourceTable> SRT) 
        : RHIGraphicsShader(RHIResourceType::GeometryShader, ShaderType::Geometry, MoveTemp(SRT)) {}
    
    virtual ~RHIGeometryShader() = default;
};

class RHIComputeShader : public RHIShader
{
  public:
    explicit RHIComputeShader(Scope<ShaderResourceTable> SRT)
        : RHIShader(RHIResourceType::ComputeShader, ShaderType::Compute, MoveTemp(SRT)) {}
};

enum class PipelineType
{
    Graphics,
    Compute
};

enum class PrimitiveTopology
{
    None = 0,
    Points,
    Lines,
    Triangles,
    LineStrip,
    TriangleStrip,
    TriangleFan
};

enum class CullMode
{
    None = 0,
    Front,
    Back,
    FrontAndBack
};

enum class FrontFace
{
    CounterClockWise,
    ClockWise
};

enum class PolygonMode
{
    Fill,
    Wireframe
};

enum class BlendFunc
{
    None,
    Normal,
};

using ShaderKey = uint64;

ShaderKey CalcShaderKey(Buffer shaderCode);

class RHIRenderPassInfo;

constexpr uint32 MaxRenderTargets = 8;

struct RenderTargetDesc
{
    struct ColorAttachmentDesc
    {
        ImageFormat format;
        bool blendEnable = false;
        BlendFunc blendFunc = BlendFunc::None;
        uint32 sampleCount = 1;
    };

    struct DepthStencilAttachmentDesc
    {
        ImageFormat format;
        uint32 sampleCount = 1;
    };

    std::vector<ColorAttachmentDesc> colorAttachmentDescs;

    std::optional<DepthStencilAttachmentDesc> depthStencilAttachmentDesc;
};

struct RHIGraphicsPipelineDesc
{
    std::vector<RHIGraphicsShader *> shaders;
    PrimitiveTopology primitiveTopology;
    CullMode cullMode;
    FrontFace frontFace = FrontFace::CounterClockWise;
    PolygonMode polygonMode;
    bool depthTest;
    RenderTargetDesc renderTargetDesc;
};

class RHIGraphicsPipeline : public RHIResource
{
  public:
    RHIGraphicsPipeline(const RHIGraphicsPipelineDesc &desc) 
        : RHIResource(RHIResourceType::GraphicsPipeline), desc(desc) {}
    
    virtual ~RHIGraphicsPipeline() = default;

    virtual void SetDynamicOffsetIndex(ShaderStage::Stage stage, const std::string &name, uint32 index) = 0;

    virtual void SetUniformBuffer(ShaderStage::Stage stage, const std::string &name, RHIBuffer *buffer) = 0;

    virtual void SetTexture(ShaderStage::Stage stage, const std::string &name, RHITexture *texture) = 0;

    virtual void ClearResources() = 0;

    RHIGraphicsPipelineDesc &GetDesc() { return desc; }

    PrimitiveTopology GetPrimitiveTopology() const { return desc.primitiveTopology; }
    
    CullMode GetCullMode() const { return desc.cullMode; }

    FrontFace GetFrontFace() const { return desc.frontFace; }

    PolygonMode GetPolygonMode() const { return desc.polygonMode; }

    std::vector<RHIGraphicsShader *> &GetShaders() { return desc.shaders; }

    bool IsDepthTestOn() const { return desc.depthTest; }

  protected:
    RHIGraphicsPipelineDesc desc;
};

struct RHIComputePipelineDesc
{
    RHIComputeShader *shader = nullptr;
};

class RHIComputePipeline : public RHIResource
{
  public:
    explicit RHIComputePipeline(const RHIComputePipelineDesc &desc)
        : RHIResource(RHIResourceType::ComputePipeline), desc(desc) {}
    virtual ~RHIComputePipeline() = default;

    virtual void SetUniformBuffer(const std::string &name, RHIBuffer *buffer) = 0;
    virtual void SetStorageBuffer(const std::string &name, RHIBuffer *buffer) = 0;
    virtual void SetTexture(const std::string &name, RHITexture *texture) = 0;
    virtual void SetStorageTexture(const std::string &name, RHITexture *texture) = 0;
    virtual void ClearResources() = 0;

    const RHIComputePipelineDesc &GetDesc() const { return desc; }

  protected:
    RHIComputePipelineDesc desc;
};

enum class AttachmentType 
{
    None = 0,
    Color,
    Depth,
    Stencil,
    DepthStencil,
    Swapchain
};

struct ClearValue
{
    union
    {
        float floatValue;
        vec2 vec2Value;
        vec3 vec3Value;
        vec4 vec4Value;
    };
    union
    {
        uint32 uintValue;
        uvec2 uvec2Value;
        uvec3 uvec3Value;
        uvec4 uvec4Value;
    };
};

enum class RHILoadOp : uint8
{
    Load,
    Clear,
    DontCare,
};

enum class RHIStoreOp : uint8
{
    Store,
    DontCare,
};

struct RHIRenderPassInfo 
{
    struct ColorAttachmentInfo
    {
        RHITexture *texture;
        ClearValue clearValue;
        RHILoadOp loadOp = RHILoadOp::Clear;
        RHIStoreOp storeOp = RHIStoreOp::Store;
        RHITextureState initialState;
        RHITextureState finalState;
    };

    std::vector<ColorAttachmentInfo> colorAttachments;

    struct DepthStencilAttachmentInfo
    {
        RHITexture *texture;
        ClearValue clearValue;
        RHILoadOp loadOp = RHILoadOp::Clear;
        RHIStoreOp storeOp = RHIStoreOp::Store;
        RHITextureState initialState;
        RHITextureState finalState;
    };

    std::optional<DepthStencilAttachmentInfo> depthStencilAttachment;
};

struct UniformParameterPath
{
    enum PathElemType { Indent, Index };
    struct PathElem 
    {
        PathElemType type;
        std::string name;
        uint32_t index;
    };
    std::vector<PathElem> elems;

    static UniformParameterPath Parse(const std::string &path);
};

class UniformBufferContent : public RefCounted
{
  public:
    UniformBufferContent(const ShaderReflection::UniformBlock *uniformBlock);

    Buffer GetData() { return buffer; }

    void SetParameter(const std::string &parameterPath, Buffer data, ShaderFundamentalType type);
    
    ScopedBuffer GetParameter(const std::string parameterPath, ShaderFundamentalType type);

  private:
    const ShaderReflection::UniformBlock *uniformBlock;

    ScopedBuffer buffer;
};

class DynamicUniformBufferContent : public RefCounted
{
  public:
    DynamicUniformBufferContent(uint32 maxSize, const ShaderReflection::UniformBlock *uniformBlock, uint32 minUniformBufferOffsetAlignment);

    Buffer GetData() { return buffer; }

    void SetParameter(uint32 index, const std::string &parameterPath, Buffer data, ShaderFundamentalType type);

  private:
    const ShaderReflection::UniformBlock *uniformBlock;

    uint32 minUniformBufferOffsetAlignment;
    uint32 maxElementCount;

    ScopedBuffer buffer;
    
};

class RHIViewport : public RHIResource
{
  public:
    RHIViewport() : RHIResource(RHIResourceType::Viewport) {}

    virtual void Resize(uint32 width, uint32 height) = 0;

    virtual ImageFormat GetFormat() const = 0;

    virtual RHITexture *GetBackendTexture() = 0;
};

}
