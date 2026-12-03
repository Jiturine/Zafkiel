#pragma once

#include "Function/RHI/RHICommandList.h"

#include <limits>

namespace Zafkiel
{

constexpr uint32 InvalidRenderGraphIndex = std::numeric_limits<uint32>::max();

template <typename Tag>
struct RenderGraphHandle
{
    // 句柄只在本次建图中有效，不能缓存到下一张图，也不能跨图传递。
    uint32 index = InvalidRenderGraphIndex;

    [[nodiscard]] explicit operator bool() const { return index != InvalidRenderGraphIndex; }
    [[nodiscard]] bool operator==(const RenderGraphHandle &) const = default;
};

struct RenderGraphTextureTag;
struct RenderGraphBufferTag;
struct RenderGraphPassTag;

using RenderGraphTextureHandle = RenderGraphHandle<RenderGraphTextureTag>;
using RenderGraphBufferHandle = RenderGraphHandle<RenderGraphBufferTag>;
using RenderGraphPassHandle = RenderGraphHandle<RenderGraphPassTag>;

enum class RenderGraphAccess : uint8
{
    Read,
    Write,
    ReadWrite,
};

// 单次访问只能指定一种用途；它不同于 RHI 创建资源时可组合的能力标记。
enum class RenderGraphTextureUsage : uint16
{
    None = 0,
    ShaderResource,
    UnorderedAccess,
    RenderTarget,
    DepthStencilRead,
    DepthStencilWrite,
    CopySource,
    CopyDestination,
    Present,
    ShaderResourceCompute,
};

enum class RenderGraphBufferUsage : uint16
{
    None = 0,
    Vertex,
    Index,
    Uniform,
    Storage,
    Indirect,
    CopySource,
    CopyDestination,
};

struct RenderGraphResourceLifetime
{
    uint32 firstPass = InvalidRenderGraphIndex;
    uint32 lastPass = InvalidRenderGraphIndex;

    [[nodiscard]] bool IsUsed() const { return firstPass != InvalidRenderGraphIndex; }
};

class RenderGraphResourcePool;

class RenderGraph
{
  public:
    RenderGraph() = default;
    RenderGraph(const RenderGraph &) = delete;
    RenderGraph &operator=(const RenderGraph &) = delete;
    RenderGraph(RenderGraph &&) = delete;
    RenderGraph &operator=(RenderGraph &&) = delete;

    // 建图阶段的声明接口；下面的资源读写声明只能在 Pass 的 setup 回调中调用。
    RenderGraphTextureHandle CreateTexture(std::string name, const RHITextureDesc &desc);
    RenderGraphTextureHandle CreateTextureView(RenderGraphTextureHandle texture, const RHITextureViewDesc &desc);
    RenderGraphBufferHandle CreateBuffer(std::string name, const RHIBufferDesc &desc);

    void Read(RenderGraphTextureHandle texture, RenderGraphTextureUsage usage);
    void Write(RenderGraphTextureHandle texture, RenderGraphTextureUsage usage);
    void ReadWrite(RenderGraphTextureHandle texture, RenderGraphTextureUsage usage);

    void Read(RenderGraphBufferHandle buffer, RenderGraphBufferUsage usage);
    void Write(RenderGraphBufferHandle buffer, RenderGraphBufferUsage usage);
    void ReadWrite(RenderGraphBufferHandle buffer, RenderGraphBufferUsage usage);

    void Export(RenderGraphTextureHandle texture, RHITextureState finalState);
    void Export(RenderGraphBufferHandle buffer, RHIResourceState finalState);
    void DependsOn(RenderGraphPassHandle pass);
    void SetSideEffect();


    // 只能在当前 Pass 的 execute 回调中访问实际的 RHI 资源。
    RHITexture *GetTexture(RenderGraphTextureHandle texture) const;
    RHIBuffer *GetBuffer(RenderGraphBufferHandle buffer) const;
    RHICommandListImmediate &GetCommandList() const;

    // setup 立即运行，execute 延迟运行；执行回调中的局部数据需要按值捕获。
    RenderGraphPassHandle AddPass(std::string name, std::function<void(RenderGraph &)> setup,
                                 std::function<void(RenderGraph &)> execute);

    RenderGraphTextureHandle ImportTexture(std::string name, Ref<RHITexture> texture,
                                           RHITextureState initialState, RHITextureState finalState);
    RenderGraphBufferHandle ImportBuffer(std::string name, Ref<RHIBuffer> buffer,
                                         RHIResourceState initialState, RHIResourceState finalState);

    void Compile();
    void Execute(RHICommandListImmediate &commandList, RenderGraphResourcePool *resourcePool = nullptr);

    [[nodiscard]] bool IsCompiled() const { return compiled; }
    [[nodiscard]] bool IsPassCulled(RenderGraphPassHandle pass) const;
    [[nodiscard]] std::vector<std::string> GetExecutionOrder() const;
    [[nodiscard]] RenderGraphResourceLifetime GetLifetime(RenderGraphTextureHandle texture) const;
    [[nodiscard]] RenderGraphResourceLifetime GetLifetime(RenderGraphBufferHandle buffer) const;
    [[nodiscard]] Ref<RHITexture> GetExportedTexture(RenderGraphTextureHandle texture) const;
    [[nodiscard]] Ref<RHIBuffer> GetExportedBuffer(RenderGraphBufferHandle buffer) const;

  private:
    enum class Phase : uint8 { Building, Setup, Executing, Complete };
    void RequireBuilding() const;
    uint32 RequireSetup() const;
    void RequireExecuting() const;

    enum class ResourceKind : uint8 { Texture, Buffer };

    struct ResourceAccess
    {
        ResourceKind kind;
        uint32 resourceIndex;
        RenderGraphAccess access;
        uint16 usage;
    };

    struct TextureResource
    {
        std::string name;
        RHITextureDesc desc;
        mutable Ref<RHITexture> physical;
        uint32 rootIndex = InvalidRenderGraphIndex;
        RHITextureSubresourceRange range;
        // 根纹理记录负责存储和状态；视图记录只指定子资源范围。
        std::vector<RHITextureState> initialStates;
        std::vector<std::optional<RHITextureState>> finalStates;
        std::vector<bool> externalRanges;
        bool keepAllocation = false;
        RenderGraphResourceLifetime lifetime;
        bool imported = false;
        bool exported = false;
        bool acquiredFromPool = false;
    };

    struct BufferResource
    {
        std::string name;
        RHIBufferDesc desc;
        Ref<RHIBuffer> physical;
        RHIResourceState initialState{RHIPipelineStage::TopOfPipeline, RHIAccessFlags::None};
        RHIResourceState finalState{RHIPipelineStage::TopOfPipeline, RHIAccessFlags::None};
        RenderGraphResourceLifetime lifetime;
        bool imported = false;
        bool exported = false;
        bool acquiredFromPool = false;
    };

    struct Pass
    {
        std::string name;
        std::vector<ResourceAccess> accesses;
        std::vector<uint32> explicitDependencies;
        std::function<void(RenderGraph &)> execute;
        bool sideEffect = false;
        bool culled = false;
    };

    void DeclareAccess(uint32 passIndex, RenderGraphTextureHandle texture, RenderGraphAccess access,
                       RenderGraphTextureUsage usage);
    void DeclareAccess(uint32 passIndex, RenderGraphBufferHandle buffer, RenderGraphAccess access,
                       RenderGraphBufferUsage usage);

    [[nodiscard]] TextureResource &GetTextureResource(RenderGraphTextureHandle texture);
    [[nodiscard]] const TextureResource &GetTextureResource(RenderGraphTextureHandle texture) const;
    [[nodiscard]] BufferResource &GetBufferResource(RenderGraphBufferHandle buffer);
    [[nodiscard]] const BufferResource &GetBufferResource(RenderGraphBufferHandle buffer) const;
    [[nodiscard]] bool PassDeclares(uint32 passIndex, ResourceKind kind, uint32 resourceIndex) const;

    RHITexture *RealizeTexture(uint32 index) const;

    template <typename Function>
    void ForEachCell(uint32 textureIndex, Function &&function) const
    {
        const auto &view = textures.at(textureIndex);
        const auto mips = textures.at(view.rootIndex).desc.mipLevels;
        for (uint32 layer = view.range.baseArrayLayer; layer < view.range.baseArrayLayer + view.range.arrayLayerCount; ++layer)
            for (uint32 mip = view.range.baseMipLevel; mip < view.range.baseMipLevel + view.range.mipLevelCount; ++mip)
                function(view.rootIndex, layer * mips + mip);
    }

    void AnalyzePasses(std::vector<std::vector<uint32>> &predecessors,
                       std::vector<std::vector<uint32>> &successors, std::vector<uint32> &roots) const;
    void CullPasses(const std::vector<std::vector<uint32>> &predecessors, std::vector<uint32> roots);
    void ComputeLifetimes();
    void AcquireResources(uint32 orderIndex, RHICommandListImmediate &commandList,
                          RenderGraphResourcePool *resourcePool,
                          std::vector<std::vector<RHITextureState>> &textureStates,
                          std::vector<RHIResourceState> &bufferStates);
    void ReleaseResources(uint32 orderIndex, RenderGraphResourcePool *resourcePool,
                          const std::vector<std::vector<RHITextureState>> &textureStates,
                          const std::vector<RHIResourceState> &bufferStates);

    std::vector<TextureResource> textures;
    std::vector<BufferResource> buffers;
    std::vector<Pass> passes;

    // 拓扑排序后的真实pass执行顺序
    std::vector<uint32> executionOrder;

    Phase phase = Phase::Building;
    uint32 activePass = InvalidRenderGraphIndex;
    RHICommandListImmediate *activeCommandList = nullptr;
    bool compiled = false;
};

}
