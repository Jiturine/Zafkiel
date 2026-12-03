#include "Function/RenderGraph/RenderGraph.h"
#include "Function/RenderGraph/RenderGraphResourcePool.h"

#include <algorithm>
#include <queue>

namespace Zafkiel
{
namespace
{

bool AccessReads(RenderGraphAccess access)
{
    return access == RenderGraphAccess::Read || access == RenderGraphAccess::ReadWrite;
}

bool AccessWrites(RenderGraphAccess access)
{
    return access == RenderGraphAccess::Write || access == RenderGraphAccess::ReadWrite;
}

RenderGraphAccess MergeAccess(RenderGraphAccess left, RenderGraphAccess right)
{
    const bool reads = AccessReads(left) || AccessReads(right);
    const bool writes = AccessWrites(left) || AccessWrites(right);
    return reads && writes ? RenderGraphAccess::ReadWrite :
           reads ? RenderGraphAccess::Read :
           RenderGraphAccess::Write;
}

void AddUniqueEdge(uint32 from, uint32 to, std::vector<std::vector<uint32>> &predecessors,
                   std::vector<std::vector<uint32>> &successors)
{
    if (from == to) return;
    auto &outgoing = successors[from];
    if (std::find(outgoing.begin(), outgoing.end(), to) != outgoing.end()) return;
    outgoing.push_back(to);
    predecessors[to].push_back(from);
}

// 将用途对应的创建能力、允许的访问方式和执行状态集中定义。
// allowedAccess 为 ReadWrite 时，允许 Read、Write 或 ReadWrite 三种声明。
struct TextureUsageInfo
{
    ImageUsageFlags requiredUsage;
    RenderGraphAccess allowedAccess;
    RHITextureState state;
};

struct BufferUsageInfo
{
    BufferUsageFlags requiredUsage;
    RenderGraphAccess allowedAccess;
    RHIResourceState state;
};

TextureUsageInfo GetUsageInfo(RenderGraphTextureUsage usage, RenderGraphAccess access)
{
    const auto shaderAccess = (AccessReads(access) ? RHIAccessFlags::ShaderRead : RHIAccessFlags::None) |
                              (AccessWrites(access) ? RHIAccessFlags::ShaderWrite : RHIAccessFlags::None);
    switch (usage)
    {
        case RenderGraphTextureUsage::ShaderResource:
            return {ImageUsageFlags::Sampled, RenderGraphAccess::Read, RHITextureState::ShaderReadGraphics()};
        case RenderGraphTextureUsage::ShaderResourceCompute:
            return {ImageUsageFlags::Sampled, RenderGraphAccess::Read, RHITextureState::ShaderReadCompute()};
        case RenderGraphTextureUsage::UnorderedAccess:
            return {ImageUsageFlags::Storage, RenderGraphAccess::ReadWrite,
                    {{RHIPipelineStage::ComputeShader, shaderAccess}, ImageLayout::General}};
        case RenderGraphTextureUsage::RenderTarget:
            return {ImageUsageFlags::ColorAttachment, RenderGraphAccess::Write, RHITextureState::ColorAttachmentWrite()};
        case RenderGraphTextureUsage::DepthStencilRead:
            return {ImageUsageFlags::DepthAttachment, RenderGraphAccess::Read, RHITextureState::DepthStencilRead()};
        case RenderGraphTextureUsage::DepthStencilWrite:
            return {ImageUsageFlags::DepthAttachment, RenderGraphAccess::Write, RHITextureState::DepthStencilWrite()};
        case RenderGraphTextureUsage::CopySource:
            return {ImageUsageFlags::CopySource, RenderGraphAccess::Read, RHITextureState::TransferSource()};
        case RenderGraphTextureUsage::CopyDestination:
            return {ImageUsageFlags::CopyDestination | ImageUsageFlags::Upload, RenderGraphAccess::Write,
                    RHITextureState::TransferDestination()};
        case RenderGraphTextureUsage::Present:
            return {ImageUsageFlags::None, RenderGraphAccess::Read, RHITextureState::Present()};
        default: Log::Fatal("Invalid RenderGraph texture usage");
    }
}

BufferUsageInfo GetUsageInfo(RenderGraphBufferUsage usage, RenderGraphAccess access)
{
    const auto shaderAccess = (AccessReads(access) ? RHIAccessFlags::ShaderRead : RHIAccessFlags::None) |
                              (AccessWrites(access) ? RHIAccessFlags::ShaderWrite : RHIAccessFlags::None);
    switch (usage)
    {
        case RenderGraphBufferUsage::Vertex:
            return {BufferUsageFlags::VertexBuffer, RenderGraphAccess::Read,
                    {RHIPipelineStage::VertexInput, RHIAccessFlags::VertexAttributeRead}};
        case RenderGraphBufferUsage::Index:
            return {BufferUsageFlags::IndexBuffer, RenderGraphAccess::Read,
                    {RHIPipelineStage::VertexInput, RHIAccessFlags::IndexRead}};
        case RenderGraphBufferUsage::Uniform:
            return {BufferUsageFlags::UniformBuffer, RenderGraphAccess::Read,
                    {RHIPipelineStage::VertexShader | RHIPipelineStage::FragmentShader, RHIAccessFlags::UniformRead}};
        case RenderGraphBufferUsage::Storage:
            return {BufferUsageFlags::StorageBuffer, RenderGraphAccess::ReadWrite,
                    {RHIPipelineStage::AllGraphics, shaderAccess}};
        case RenderGraphBufferUsage::Indirect:
            return {BufferUsageFlags::IndirectBuffer, RenderGraphAccess::Read,
                    {RHIPipelineStage::DrawIndirect, RHIAccessFlags::IndirectCommandRead}};
        case RenderGraphBufferUsage::CopySource:
            return {BufferUsageFlags::CopySource, RenderGraphAccess::Read, RHIResourceState::TransferSource()};
        case RenderGraphBufferUsage::CopyDestination:
            return {BufferUsageFlags::CopyDestination, RenderGraphAccess::Write, RHIResourceState::TransferDestination()};
        default: Log::Fatal("Invalid RenderGraph buffer usage");
    }
}

}

void RenderGraph::RequireBuilding() const
{
    if (compiled || (phase != Phase::Building && phase != Phase::Setup))
        Log::Fatal("RenderGraph declarations are only allowed before compilation");
}
uint32 RenderGraph::RequireSetup() const
{
    if (phase != Phase::Setup || activePass == InvalidRenderGraphIndex)
        Log::Fatal("RenderGraph pass access must be declared inside a setup callback");
    return activePass;
}
void RenderGraph::RequireExecuting() const
{
    if (phase != Phase::Executing || activePass == InvalidRenderGraphIndex || !activeCommandList)
        Log::Fatal("RenderGraph physical resources are only available inside an execute callback");
}
RHICommandListImmediate &RenderGraph::GetCommandList() const
{
    RequireExecuting();
    return *activeCommandList;
}

void RenderGraph::Read(RenderGraphTextureHandle texture, RenderGraphTextureUsage usage)
{
    DeclareAccess(RequireSetup(), texture, RenderGraphAccess::Read, usage);
}

void RenderGraph::Write(RenderGraphTextureHandle texture, RenderGraphTextureUsage usage)
{
    DeclareAccess(RequireSetup(), texture, RenderGraphAccess::Write, usage);
}

void RenderGraph::ReadWrite(RenderGraphTextureHandle texture, RenderGraphTextureUsage usage)
{
    DeclareAccess(RequireSetup(), texture, RenderGraphAccess::ReadWrite, usage);
}

void RenderGraph::Read(RenderGraphBufferHandle buffer, RenderGraphBufferUsage usage)
{
    DeclareAccess(RequireSetup(), buffer, RenderGraphAccess::Read, usage);
}

void RenderGraph::Write(RenderGraphBufferHandle buffer, RenderGraphBufferUsage usage)
{
    DeclareAccess(RequireSetup(), buffer, RenderGraphAccess::Write, usage);
}

void RenderGraph::ReadWrite(RenderGraphBufferHandle buffer, RenderGraphBufferUsage usage)
{
    DeclareAccess(RequireSetup(), buffer, RenderGraphAccess::ReadWrite, usage);
}

void RenderGraph::DependsOn(RenderGraphPassHandle dependency)
{
    const uint32 passIndex = RequireSetup();
    if (!dependency || dependency.index >= passes.size())
        Log::Fatal("Invalid RenderGraph pass dependency");
    if (dependency.index == passIndex) Log::Fatal("A RenderGraph pass cannot depend on itself");
    passes[passIndex].explicitDependencies.push_back(dependency.index);
}

void RenderGraph::SetSideEffect()
{
    passes[RequireSetup()].sideEffect = true;
}

RHITexture *RenderGraph::GetTexture(RenderGraphTextureHandle texture) const
{
    RequireExecuting();
    (void)GetTextureResource(texture);
    if (!PassDeclares(activePass, RenderGraph::ResourceKind::Texture, texture.index))
        Log::Fatal("Pass attempted to use an undeclared RenderGraph texture");
    return RealizeTexture(texture.index);
}

RHIBuffer *RenderGraph::GetBuffer(RenderGraphBufferHandle buffer) const
{
    RequireExecuting();
    const auto &resource = GetBufferResource(buffer);
    if (!PassDeclares(activePass, RenderGraph::ResourceKind::Buffer, buffer.index))
        Log::Fatal("Pass attempted to use an undeclared RenderGraph buffer");
    if (!resource.physical) Log::Fatal("RenderGraph buffer has not been realized");
    activeCommandList->RetainForSubmission(resource.physical);
    return resource.physical.get();
}

RenderGraphPassHandle RenderGraph::AddPass(std::string name, std::function<void(RenderGraph &)> setup,
                                          std::function<void(RenderGraph &)> execute)
{
    RequireBuilding();
    if (phase != Phase::Building) Log::Fatal("Nested RenderGraph::AddPass is not supported");
    if (name.empty()) Log::Fatal("RenderGraph pass name cannot be empty");
    if (!setup || !execute) Log::Fatal("RenderGraph pass callbacks cannot be empty");
    const uint32 index = static_cast<uint32>(passes.size());
    passes.push_back({.name = MoveTemp(name), .execute = MoveTemp(execute)});
    phase = Phase::Setup;
    activePass = index;
    setup(*this);
    activePass = InvalidRenderGraphIndex;
    phase = Phase::Building;
    return {index};
}

RenderGraphTextureHandle RenderGraph::CreateTexture(std::string name, const RHITextureDesc &desc)
{
    RequireBuilding();
    if (name.empty()) Log::Fatal("RenderGraph texture name cannot be empty");
    if (desc.width == 0 || desc.height == 0)
        Log::Fatal("RenderGraph texture dimensions must be non-zero");
    if (desc.format == ImageFormat::None)
        Log::Fatal("RenderGraph texture format cannot be None");
    if (desc.usages == ImageUsageFlags::None)
        Log::Fatal("RenderGraph texture must declare an RHI usage");
    if (desc.sampleCount == 0 ||
        (desc.sampleCount & (desc.sampleCount - 1)) != 0 || desc.sampleCount > 64)
        Log::Fatal("RenderGraph texture sample count must be a power of two between 1 and 64");
    const uint32 index = static_cast<uint32>(textures.size());
    if (!desc.mipLevels || !desc.arrayLayers) Log::Fatal("Texture mip/layer count must be nonzero");
    textures.push_back({.name = MoveTemp(name), .desc = desc, .rootIndex = index,
        .range = {0, desc.mipLevels, 0, desc.arrayLayers},
        .initialStates = std::vector<RHITextureState>(desc.mipLevels * desc.arrayLayers, desc.initialState),
        .finalStates = std::vector<std::optional<RHITextureState>>(desc.mipLevels * desc.arrayLayers),
        .externalRanges = std::vector<bool>(desc.mipLevels * desc.arrayLayers, false)});
    return {index};
}

RenderGraphTextureHandle RenderGraph::CreateTextureView(RenderGraphTextureHandle parent, const RHITextureViewDesc &desc)
{
    RequireBuilding();
    const auto &source = GetTextureResource(parent);
    const auto local = ResolveTextureSubresourceRange(source.desc, desc);
    const auto root = source.rootIndex;
    const auto name = source.name + ".View";
    auto absolute = desc;
    absolute.subresources = {source.range.baseMipLevel + local.baseMipLevel, local.mipLevelCount,
        source.range.baseArrayLayer + local.baseArrayLayer, local.arrayLayerCount};
    const auto physicalDesc = ResolveTextureViewDesc(textures[root].desc, absolute);
    const auto index = uint32(textures.size());
    textures.push_back({.name = name, .desc = physicalDesc, .rootIndex = root, .range = absolute.subresources,
        .imported = textures[root].imported});
    return {index};
}

RHITexture *RenderGraph::RealizeTexture(uint32 index) const
{
    const auto &view = textures.at(index);
    const auto &root = textures.at(view.rootIndex);
    if (!root.physical) Log::Fatal("RenderGraph texture storage has not been realized");
    if (!view.physical)
        view.physical = activeCommandList->CreateTextureView(root.physical.get(),
            {.dimension = view.desc.dimension, .subresources = view.range});
    activeCommandList->RetainForSubmission(view.physical);
    return view.physical.get();
}

RenderGraphBufferHandle RenderGraph::CreateBuffer(std::string name, const RHIBufferDesc &desc)
{
    RequireBuilding();
    if (name.empty()) Log::Fatal("RenderGraph buffer name cannot be empty");
    if (desc.size == 0) Log::Fatal("RenderGraph buffer size must be non-zero");
    if (desc.usages == BufferUsageFlags::None)
        Log::Fatal("RenderGraph buffer must declare an RHI usage");
    const bool isStatic = EnumHasAnyFlags(desc.usages, BufferUsageFlags::Static);
    const bool isDynamic = EnumHasAnyFlags(desc.usages, BufferUsageFlags::Dynamic);
    if (isStatic == isDynamic)
        Log::Fatal("RenderGraph buffer must declare exactly one of Static or Dynamic");
    const uint32 index = static_cast<uint32>(buffers.size());
    buffers.push_back({.name = MoveTemp(name), .desc = desc});
    return {index};
}

RenderGraphTextureHandle RenderGraph::ImportTexture(std::string name, Ref<RHITexture> texture,
    RHITextureState initialState, RHITextureState finalState)
{
    RequireBuilding();
    if (name.empty() || !texture) Log::Fatal("Imported texture requires a name and texture");
    auto *owner = texture->GetOwnerTexture();
    uint32 root = InvalidRenderGraphIndex;
    for (uint32 i = 0; i < textures.size(); ++i)
        if (textures[i].rootIndex == i && textures[i].physical.get() == owner) { root = i; break; }
    if (root == InvalidRenderGraphIndex)
    {
        root = CreateTexture(name + ".Storage", owner->GetDesc()).index;
        textures[root].physical = owner;
        textures[root].imported = true;
    }
    const auto range = texture->GetSubresourceRange();
    uint32 index = root;
    if (texture.get() != owner)
    {
        index = uint32(textures.size());
        textures.push_back({.name = name, .desc = texture->GetDesc(), .physical = texture,
            .rootIndex = root, .range = range, .imported = true});
    }
    ForEachCell(index, [&](uint32 storage, uint32 cell) {
        auto &record = textures[storage];
        if (record.externalRanges[cell] &&
            (record.initialStates[cell] != initialState || record.finalStates[cell] != finalState))
            Log::Fatal("Overlapping imported texture views declare conflicting states");
        if (record.finalStates[cell] && record.finalStates[cell] != finalState)
            Log::Fatal("Conflicting imported/exported texture final states");
        record.externalRanges[cell] = true;
        record.initialStates[cell] = initialState;
        record.finalStates[cell] = finalState;
    });
    return {index};
}

RenderGraphBufferHandle RenderGraph::ImportBuffer(std::string name, Ref<RHIBuffer> buffer,
                                                  RHIResourceState initialState, RHIResourceState finalState)
{
    RequireBuilding();
    if (name.empty()) Log::Fatal("Imported RenderGraph buffer name cannot be empty");
    if (!buffer) Log::Fatal("Cannot import a null RenderGraph buffer");
    const uint32 index = static_cast<uint32>(buffers.size());
    buffers.push_back({.name = MoveTemp(name), .desc = buffer->GetDesc(), .physical = MoveTemp(buffer),
                       .initialState = initialState, .finalState = finalState, .imported = true});
    return {index};
}

void RenderGraph::DeclareAccess(uint32 passIndex, RenderGraphTextureHandle texture, RenderGraphAccess access,
                                RenderGraphTextureUsage usage)
{
    (void)GetTextureResource(texture);
    const auto info = GetUsageInfo(usage, access);
    if (info.allowedAccess != RenderGraphAccess::ReadWrite && info.allowedAccess != access)
        Log::Fatal("RenderGraph texture usage is incompatible with its Read/Write declaration");
    if (info.requiredUsage != ImageUsageFlags::None &&
        !EnumHasAnyFlags(textures[texture.index].desc.usages, info.requiredUsage))
        Log::Fatal("RenderGraph texture usage is absent from its RHI texture description");
    if (usage == RenderGraphTextureUsage::Present && !textures[texture.index].imported)
        Log::Fatal("Only imported textures may be presented");
    const auto &view = textures[texture.index];
    for (const auto &item : passes.at(passIndex).accesses)
    {
        if (item.kind != ResourceKind::Texture) continue;
        const auto &other = textures[item.resourceIndex];
        const auto &a = view.range; const auto &b = other.range;
        const bool overlaps = view.rootIndex == other.rootIndex &&
            a.baseMipLevel < b.baseMipLevel + b.mipLevelCount && b.baseMipLevel < a.baseMipLevel + a.mipLevelCount &&
            a.baseArrayLayer < b.baseArrayLayer + b.arrayLayerCount && b.baseArrayLayer < a.baseArrayLayer + a.arrayLayerCount;
        if (overlaps && item.usage != static_cast<uint16>(usage))
            Log::Fatal("Overlapping texture subresources have incompatible usages in one pass");
    }
    auto &accesses = passes.at(passIndex).accesses;
    auto found = std::find_if(accesses.begin(), accesses.end(), [&](const ResourceAccess &item)
    {
        return item.kind == ResourceKind::Texture && item.resourceIndex == texture.index;
    });
    if (found == accesses.end()) accesses.push_back({ResourceKind::Texture, texture.index, access, static_cast<uint16>(usage)});
    else
    {
        if (found->usage != static_cast<uint16>(usage))
            Log::Fatal("A texture cannot use multiple incompatible usages in the same pass");
        found->access = MergeAccess(found->access, access);
    }
}

void RenderGraph::DeclareAccess(uint32 passIndex, RenderGraphBufferHandle buffer, RenderGraphAccess access,
                                RenderGraphBufferUsage usage)
{
    (void)GetBufferResource(buffer);
    const auto info = GetUsageInfo(usage, access);
    if (info.allowedAccess != RenderGraphAccess::ReadWrite && info.allowedAccess != access)
        Log::Fatal("RenderGraph buffer usage is incompatible with its Read/Write declaration");
    if (!EnumHasAnyFlags(buffers[buffer.index].desc.usages, info.requiredUsage))
        Log::Fatal("RenderGraph buffer usage is absent from its RHI buffer description");
    auto &accesses = passes.at(passIndex).accesses;
    auto found = std::find_if(accesses.begin(), accesses.end(), [&](const ResourceAccess &item)
    {
        return item.kind == ResourceKind::Buffer && item.resourceIndex == buffer.index;
    });
    if (found == accesses.end()) accesses.push_back({ResourceKind::Buffer, buffer.index, access, static_cast<uint16>(usage)});
    else
    {
        if (found->usage != static_cast<uint16>(usage))
            Log::Fatal("A buffer cannot use multiple incompatible usages in the same pass");
        found->access = MergeAccess(found->access, access);
    }
}

void RenderGraph::Export(RenderGraphTextureHandle texture, RHITextureState finalState)
{
    RequireBuilding();
    auto &resource = GetTextureResource(texture);
    resource.exported = true;
    textures[resource.rootIndex].keepAllocation = true;
    ForEachCell(texture.index, [&](uint32 root, uint32 cell) {
        auto &state = textures[root].finalStates[cell];
        if (state && state != finalState) Log::Fatal("Overlapping texture exports declare conflicting final states");
        state = finalState;
    });
}

void RenderGraph::Export(RenderGraphBufferHandle buffer, RHIResourceState finalState)
{
    RequireBuilding();
    auto &resource = GetBufferResource(buffer);
    resource.exported = true;
    resource.finalState = finalState;
}

RenderGraph::TextureResource &RenderGraph::GetTextureResource(RenderGraphTextureHandle texture)
{
    if (!texture || texture.index >= textures.size())
        Log::Fatal("Invalid RenderGraph texture handle");
    return textures[texture.index];
}

const RenderGraph::TextureResource &RenderGraph::GetTextureResource(RenderGraphTextureHandle texture) const
{
    if (!texture || texture.index >= textures.size())
        Log::Fatal("Invalid RenderGraph texture handle");
    return textures[texture.index];
}

RenderGraph::BufferResource &RenderGraph::GetBufferResource(RenderGraphBufferHandle buffer)
{
    if (!buffer || buffer.index >= buffers.size())
        Log::Fatal("Invalid RenderGraph buffer handle");
    return buffers[buffer.index];
}

const RenderGraph::BufferResource &RenderGraph::GetBufferResource(RenderGraphBufferHandle buffer) const
{
    if (!buffer || buffer.index >= buffers.size())
        Log::Fatal("Invalid RenderGraph buffer handle");
    return buffers[buffer.index];
}

bool RenderGraph::PassDeclares(uint32 passIndex, ResourceKind kind, uint32 resourceIndex) const
{
    const auto &accesses = passes.at(passIndex).accesses;
    return std::ranges::any_of(accesses, [&](const ResourceAccess &access)
    {
        return access.kind == kind && access.resourceIndex == resourceIndex;
    });
}

void RenderGraph::AnalyzePasses(std::vector<std::vector<uint32>> &predecessors,
    std::vector<std::vector<uint32>> &successors, std::vector<uint32> &roots) const
{
    predecessors.assign(passes.size(), {});
    successors.assign(passes.size(), {});
    roots.clear();
    // 初始化检查、依赖构建和裁剪根统计共用同一份子资源访问历史。
    struct History
    {
        bool initialized = false;
        uint32 writer = InvalidRenderGraphIndex;
        std::vector<uint32> readers;
    };
    std::vector<std::vector<History>> histories(textures.size());
    for (uint32 i = 0; i < textures.size(); ++i)
    {
        if (textures[i].rootIndex != i) continue;
        histories[i].resize(textures[i].initialStates.size());
        for (uint32 cell = 0; cell < histories[i].size(); ++cell)
            histories[i][cell].initialized = textures[i].externalRanges[cell] &&
                textures[i].initialStates[cell].layout != ImageLayout::Undefined;
    }
    std::vector<History> bufferHistories(buffers.size());
    for (uint32 i = 0; i < buffers.size(); ++i) bufferHistories[i].initialized = buffers[i].imported;

    auto process = [&](History &history, uint32 pass, RenderGraphAccess access) {
        if (AccessReads(access) && history.writer != InvalidRenderGraphIndex)
            AddUniqueEdge(history.writer, pass, predecessors, successors);
        if (AccessWrites(access))
        {
            if (history.writer != InvalidRenderGraphIndex) AddUniqueEdge(history.writer, pass, predecessors, successors);
            for (auto reader : history.readers) AddUniqueEdge(reader, pass, predecessors, successors);
            history.readers.clear();
            history.writer = pass;
            history.initialized = true;
        }
        else if (std::find(history.readers.begin(), history.readers.end(), pass) == history.readers.end())
            history.readers.push_back(pass);
    };
    for (uint32 i = 0; i < passes.size(); ++i)
    {
        const auto &pass = passes[i];
        if (pass.sideEffect) roots.push_back(i);
        for (auto predecessor : pass.explicitDependencies) AddUniqueEdge(predecessor, i, predecessors, successors);
        // 所有读取都根据 Pass 开始时的状态检查，不能把同一 Pass 中其他视图的写入当作已初始化。
        for (const auto &access : pass.accesses)
        {
            if (!AccessReads(access.access)) continue;
            if (access.kind == ResourceKind::Texture)
                ForEachCell(access.resourceIndex, [&](uint32 root, uint32 cell) {
                    if (!histories[root][cell].initialized)
                        Log::Fatal("Pass '{}' reads an uninitialized texture subresource", pass.name);
                });
            else if (!bufferHistories[access.resourceIndex].initialized)
                Log::Fatal("Pass '{}' reads a buffer before its first write", pass.name);
        }
        for (const auto &access : pass.accesses)
        {
            if (access.kind == ResourceKind::Texture)
            {
                if (static_cast<RenderGraphTextureUsage>(access.usage) == RenderGraphTextureUsage::Present)
                    roots.push_back(i);
                ForEachCell(access.resourceIndex, [&](uint32 root, uint32 cell) {
                    process(histories[root][cell], i, access.access);
                });
            }
            else process(bufferHistories[access.resourceIndex], i, access.access);
        }
    }
    for (uint32 i = 0; i < textures.size(); ++i)
        if (textures[i].exported) ForEachCell(i, [&](uint32 root, uint32 cell) {
            if (!histories[root][cell].initialized) Log::Fatal("Exported texture subresource is never initialized");
        });
    for (uint32 root = 0; root < textures.size(); ++root)
        for (uint32 cell = 0; cell < histories[root].size(); ++cell)
            if (textures[root].finalStates[cell] && histories[root][cell].writer != InvalidRenderGraphIndex)
                roots.push_back(histories[root][cell].writer);
    for (uint32 i = 0; i < buffers.size(); ++i)
    {
        if (buffers[i].exported && !bufferHistories[i].initialized) Log::Fatal("Exported buffer is never written");
        if ((buffers[i].imported || buffers[i].exported) && bufferHistories[i].writer != InvalidRenderGraphIndex)
            roots.push_back(bufferHistories[i].writer);
    }
}

void RenderGraph::CullPasses(const std::vector<std::vector<uint32>> &predecessors, std::vector<uint32> roots)
{
    std::vector<bool> active(passes.size());
    while (!roots.empty())
    {
        auto pass = roots.back(); roots.pop_back();
        if (active[pass]) continue;
        active[pass] = true;
        for (auto predecessor : predecessors[pass]) roots.push_back(predecessor);
    }
    for (uint32 i = 0; i < passes.size(); ++i) passes[i].culled = !active[i];
}

void RenderGraph::ComputeLifetimes()
{
    for (auto &texture : textures) texture.lifetime = {};
    for (auto &buffer : buffers) buffer.lifetime = {};

    for (uint32 orderIndex = 0; orderIndex < executionOrder.size(); ++orderIndex)
    {
        const uint32 passIndex = executionOrder[orderIndex];
        for (const ResourceAccess &access : passes[passIndex].accesses)
        {
            auto touch = [&](RenderGraphResourceLifetime &lifetime) {
                if (!lifetime.IsUsed()) lifetime.firstPass = orderIndex;
                lifetime.lastPass = orderIndex;
            };
            if (access.kind == ResourceKind::Texture)
            {
                touch(textures[access.resourceIndex].lifetime);
                touch(textures[textures[access.resourceIndex].rootIndex].lifetime);
            }
            else touch(buffers[access.resourceIndex].lifetime);
        }
    }
}

void RenderGraph::Compile()
{
    if (phase != Phase::Building) Log::Fatal("RenderGraph::Compile must run outside pass callbacks");
    if (compiled) return;
    std::vector<std::vector<uint32>> predecessors;
    std::vector<std::vector<uint32>> successors;
    std::vector<uint32> roots;
    AnalyzePasses(predecessors, successors, roots);
    CullPasses(predecessors, MoveTemp(roots));

    std::vector<uint32> indegree(passes.size());
    uint32 activeCount = 0;
    for (uint32 i = 0; i < passes.size(); ++i)
    {
        if (passes[i].culled) continue;
        ++activeCount;
        for (uint32 predecessor : predecessors[i])
            if (!passes[predecessor].culled) ++indegree[i];
    }

    std::priority_queue<uint32, std::vector<uint32>, std::greater<>> ready;
    for (uint32 i = 0; i < passes.size(); ++i)
        if (!passes[i].culled && indegree[i] == 0) ready.push(i);

    executionOrder.clear();
    while (!ready.empty())
    {
        const uint32 passIndex = ready.top();
        ready.pop();
        executionOrder.push_back(passIndex);
        for (uint32 successor : successors[passIndex])
            if (!passes[successor].culled && --indegree[successor] == 0) ready.push(successor);
    }

    if (executionOrder.size() != activeCount)
        Log::Fatal("RenderGraph contains a dependency cycle");

    ComputeLifetimes();
    compiled = true;
}

void RenderGraph::AcquireResources(uint32 orderIndex, RHICommandListImmediate &commandList,
                                   RenderGraphResourcePool *resourcePool,
                                   std::vector<std::vector<RHITextureState>> &textureStates,
                                   std::vector<RHIResourceState> &bufferStates)
{
    for (uint32 i = 0; i < textures.size(); ++i)
    {
        TextureResource &texture = textures[i];
        if (texture.rootIndex != i || texture.imported || !texture.lifetime.IsUsed() || texture.lifetime.firstPass != orderIndex)
            continue;

        // 导出的资源在图销毁后仍然存活，因此这里不能把所有权交回临时资源池。
        if (resourcePool && !texture.keepAllocation)
        {
            auto allocation = resourcePool->AcquireTexture(texture.desc, commandList);
            texture.physical = MoveTemp(allocation.texture);
            textureStates[i] = MoveTemp(allocation.states);
            texture.acquiredFromPool = true;
        }
        else
        {
            texture.physical = commandList.CreateTexture(texture.desc);
            textureStates[i] = texture.initialStates;
            texture.acquiredFromPool = false;
        }
    }

    for (uint32 i = 0; i < buffers.size(); ++i)
    {
        BufferResource &buffer = buffers[i];
        if (buffer.imported || !buffer.lifetime.IsUsed() || buffer.lifetime.firstPass != orderIndex)
            continue;

        if (resourcePool && !buffer.exported)
        {
            auto allocation = resourcePool->AcquireBuffer(buffer.desc, commandList);
            buffer.physical = MoveTemp(allocation.buffer);
            bufferStates[i] = allocation.state;
            buffer.acquiredFromPool = true;
        }
        else
        {
            buffer.physical = commandList.CreateBuffer(buffer.desc);
            bufferStates[i] = buffer.initialState;
            buffer.acquiredFromPool = false;
        }
    }
}

void RenderGraph::ReleaseResources(uint32 orderIndex, RenderGraphResourcePool *resourcePool,
                                   const std::vector<std::vector<RHITextureState>> &textureStates,
                                   const std::vector<RHIResourceState> &bufferStates)
{
    if (!resourcePool) return;

    for (uint32 i = 0; i < textures.size(); ++i)
    {
        TextureResource &texture = textures[i];
        if (texture.rootIndex == i && !texture.imported && !texture.keepAllocation && texture.physical &&
            texture.lifetime.lastPass == orderIndex)
        {
            resourcePool->ReleaseTexture(texture.physical, textureStates[i]);
            for (auto &view : textures) if (view.rootIndex == i) view.physical = nullptr;
            texture.acquiredFromPool = false;
        }
    }

    for (uint32 i = 0; i < buffers.size(); ++i)
    {
        BufferResource &buffer = buffers[i];
        if (!buffer.imported && !buffer.exported && buffer.physical &&
            buffer.lifetime.lastPass == orderIndex)
        {
            resourcePool->ReleaseBuffer(buffer.physical, bufferStates[i]);
            buffer.physical = nullptr;
            buffer.acquiredFromPool = false;
        }
    }
}


void RenderGraph::Execute(RHICommandListImmediate &commandList, RenderGraphResourcePool *resourcePool)
{
    if (phase != Phase::Building) Log::Fatal("A RenderGraph can only execute once, outside pass callbacks");
    Compile();
    phase = Phase::Executing;
    activeCommandList = &commandList;
    std::vector<std::vector<RHITextureState>> textureStates(textures.size());
    std::vector<std::vector<std::optional<RenderGraphAccess>>> previousTextureAccess(textures.size());
    for (uint32 i = 0; i < textures.size(); ++i)
    {
        textureStates[i] = textures[i].initialStates;
        previousTextureAccess[i].resize(textureStates[i].size());
    }
    std::vector<RHIResourceState> bufferStates;
    for (const auto &buffer : buffers) bufferStates.push_back(buffer.initialState);
    std::vector<std::optional<RenderGraphAccess>> previousBufferAccess(buffers.size());
    auto rangeFor = [&](uint32 root, uint32 cell) {
        const auto mips = textures[root].desc.mipLevels;
        return RHITextureSubresourceRange{cell % mips, 1, cell / mips, 1};
    };
    for (uint32 order = 0; order < executionOrder.size(); ++order)
    {
        AcquireResources(order, commandList, resourcePool, textureStates, bufferStates);
        const auto pass = executionOrder[order];
        std::vector<RHITextureBarrier> textureBarriers;
        std::vector<RHIBufferBarrier> bufferBarriers;
        // 合并同一存储的各视图访问，确保每个子资源单元在一个 Pass 中只生成一次屏障和状态更新。
        struct CellAccess { RenderGraphAccess access; uint16 usage; };
        std::map<std::pair<uint32,uint32>, CellAccess> cells;
        for (const auto &access : passes[pass].accesses)
        {
            if (access.kind == ResourceKind::Texture)
                ForEachCell(access.resourceIndex, [&](uint32 root, uint32 cell) {
                    auto [it, inserted] = cells.try_emplace({root,cell}, CellAccess{access.access,access.usage});
                    if (!inserted) it->second.access = MergeAccess(it->second.access, access.access);
                });
            else
            {
                auto index = access.resourceIndex;
                const auto required = GetUsageInfo(static_cast<RenderGraphBufferUsage>(access.usage), access.access).state;
                auto previous = previousBufferAccess[index];
                const bool hazard = previous && (AccessWrites(*previous) || AccessWrites(access.access));
                if (bufferStates[index] != required || hazard || (!previous && buffers[index].acquiredFromPool))
                    bufferBarriers.push_back({buffers[index].physical.get(), bufferStates[index], required});
                bufferStates[index] = required; previousBufferAccess[index] = access.access;
            }
        }
        for (const auto &[key, access] : cells)
        {
            const auto [root,cell] = key;
            const auto required = GetUsageInfo(static_cast<RenderGraphTextureUsage>(access.usage), access.access).state;
            auto previous = previousTextureAccess[root][cell];
            const bool hazard = previous && (AccessWrites(*previous) || AccessWrites(access.access));
            if (textureStates[root][cell] != required || hazard || (!previous && textures[root].acquiredFromPool))
                textureBarriers.push_back({textures[root].physical.get(), textureStates[root][cell], required, rangeFor(root,cell)});
            textureStates[root][cell] = required; previousTextureAccess[root][cell] = access.access;
        }
        if (!textureBarriers.empty() || !bufferBarriers.empty()) commandList.ResourceBarrier(textureBarriers, bufferBarriers);
        activePass = pass;
        if (passes[pass].execute) passes[pass].execute(*this);
        activePass = InvalidRenderGraphIndex;
        ReleaseResources(order, resourcePool, textureStates, bufferStates);
    }
    std::vector<RHITextureBarrier> textureBarriers;
    std::vector<RHIBufferBarrier> bufferBarriers;
    for (uint32 i = 0; i < textures.size(); ++i)
    {
        const auto &texture = textures[i];
        if (texture.exported && textures[texture.rootIndex].physical) RealizeTexture(i);
        if (texture.rootIndex != i || !texture.lifetime.IsUsed()) continue;
        for (uint32 cell = 0; cell < texture.finalStates.size(); ++cell)
            if (texture.finalStates[cell] && textureStates[i][cell] != *texture.finalStates[cell])
                textureBarriers.push_back({texture.physical.get(), textureStates[i][cell], *texture.finalStates[cell], rangeFor(i,cell)});
    }
    for (uint32 i = 0; i < buffers.size(); ++i)
        if ((buffers[i].imported || buffers[i].exported) && buffers[i].lifetime.IsUsed() && bufferStates[i] != buffers[i].finalState)
            bufferBarriers.push_back({buffers[i].physical.get(), bufferStates[i], buffers[i].finalState});
    if (!textureBarriers.empty() || !bufferBarriers.empty()) commandList.ResourceBarrier(textureBarriers, bufferBarriers);
    activeCommandList = nullptr; phase = Phase::Complete;
}

bool RenderGraph::IsPassCulled(RenderGraphPassHandle pass) const
{
    if (!compiled) Log::Fatal("RenderGraph must be compiled before querying pass state");
    if (!pass || pass.index >= passes.size())
        Log::Fatal("Invalid RenderGraph pass handle");
    return passes[pass.index].culled;
}

std::vector<std::string> RenderGraph::GetExecutionOrder() const
{
    if (!compiled) Log::Fatal("RenderGraph must be compiled before querying execution order");
    std::vector<std::string> names;
    names.reserve(executionOrder.size());
    for (uint32 index : executionOrder) names.push_back(passes[index].name);
    return names;
}

RenderGraphResourceLifetime RenderGraph::GetLifetime(RenderGraphTextureHandle texture) const
{
    if (!compiled) Log::Fatal("RenderGraph must be compiled before querying resource lifetime");
    return GetTextureResource(texture).lifetime;
}

RenderGraphResourceLifetime RenderGraph::GetLifetime(RenderGraphBufferHandle buffer) const
{
    if (!compiled) Log::Fatal("RenderGraph must be compiled before querying resource lifetime");
    return GetBufferResource(buffer).lifetime;
}

Ref<RHITexture> RenderGraph::GetExportedTexture(RenderGraphTextureHandle texture) const
{
    if (phase != Phase::Complete) Log::Fatal("RenderGraph must finish execution before extracting a texture");
    const auto &resource = GetTextureResource(texture);
    if (!resource.exported) Log::Fatal("RenderGraph texture was not exported");
    if (!resource.physical) Log::Fatal("RenderGraph must be executed before retrieving an exported texture");
    return resource.physical;
}

Ref<RHIBuffer> RenderGraph::GetExportedBuffer(RenderGraphBufferHandle buffer) const
{
    if (phase != Phase::Complete) Log::Fatal("RenderGraph must finish execution before extracting a buffer");
    const auto &resource = GetBufferResource(buffer);
    if (!resource.exported) Log::Fatal("RenderGraph buffer was not exported");
    if (!resource.physical) Log::Fatal("RenderGraph must be executed before retrieving an exported buffer");
    return resource.physical;
}

}
