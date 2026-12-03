#include "Function/RenderGraph/RenderGraphResourcePool.h"

#include "Function/RHI/RHICommandList.h"

namespace Zafkiel
{
namespace
{

bool Matches(const RHITextureDesc &left, const RHITextureDesc &right)
{
    return left.width == right.width && left.height == right.height &&
           left.format == right.format && left.usages == right.usages &&
           left.wrap == right.wrap && left.filter == right.filter &&
           left.sampleCount == right.sampleCount && left.dimension == right.dimension &&
           left.mipLevels == right.mipLevels && left.arrayLayers == right.arrayLayers;
}

bool Matches(const RHIBufferDesc &left, const RHIBufferDesc &right)
{
    return left.size == right.size && left.usages == right.usages;
}

}

RenderGraphResourcePool::TextureAllocation RenderGraphResourcePool::AcquireTexture(
    const RHITextureDesc &desc, RHICommandListImmediate &commandList)
{
    for (TextureEntry &entry : textures)
    {
        if (!entry.inUse && Matches(entry.desc, desc))
        {
            entry.inUse = true;
            entry.usedSinceSubmit = true;
            return {entry.texture, entry.states};
        }
    }

    Ref<RHITexture> texture = commandList.CreateTexture(desc);
    std::vector<RHITextureState> states(desc.mipLevels * desc.arrayLayers, desc.initialState);
    textures.push_back({.desc = desc, .texture = texture, .states = states,
                        .inUse = true, .usedSinceSubmit = true});
    return {texture, states};
}

void RenderGraphResourcePool::ReleaseTexture(const Ref<RHITexture> &texture, const std::vector<RHITextureState> &states)
{
    if (!texture) return;
    for (TextureEntry &entry : textures)
    {
        if (entry.texture == texture)
        {
            if (!entry.inUse) Log::Fatal("RenderGraph texture was released more than once");
            if (states.size() != entry.states.size()) Log::Fatal("Incorrect pooled texture subresource state count");
            entry.states = states;
            entry.inUse = false;
            return;
        }
    }
    Log::Fatal("RenderGraphResourcePool does not own this texture");
}

RenderGraphResourcePool::BufferAllocation RenderGraphResourcePool::AcquireBuffer(
    const RHIBufferDesc &desc, RHICommandListImmediate &commandList)
{
    for (BufferEntry &entry : buffers)
    {
        if (!entry.inUse && Matches(entry.desc, desc))
        {
            entry.inUse = true;
            entry.usedSinceSubmit = true;
            return {entry.buffer, entry.state};
        }
    }

    Ref<RHIBuffer> buffer = commandList.CreateBuffer(desc);
    const RHIResourceState initialState{RHIPipelineStage::TopOfPipeline, RHIAccessFlags::None};
    buffers.push_back({.desc = desc, .buffer = buffer, .state = initialState,
                       .inUse = true, .usedSinceSubmit = true});
    return {buffer, initialState};
}

void RenderGraphResourcePool::OnSubmitted(RHISubmissionId submission, RHISubmissionId completedSubmission,
                                          uint32 retentionSubmissions)
{
    for (TextureEntry &entry : textures)
    {
        if (!entry.usedSinceSubmit) continue;
        entry.lastUseSubmission = submission;
        entry.usedSinceSubmit = false;
    }
    for (BufferEntry &entry : buffers)
    {
        if (!entry.usedSinceSubmit) continue;
        entry.lastUseSubmission = submission;
        entry.usedSinceSubmit = false;
    }

    auto isExpired = [=](const auto &entry)
    {
        return !entry.inUse && !entry.usedSinceSubmit && entry.lastUseSubmission != 0 &&
               entry.lastUseSubmission <= completedSubmission &&
               submission > entry.lastUseSubmission &&
               submission - entry.lastUseSubmission > retentionSubmissions;
    };
    std::erase_if(textures, isExpired);
    std::erase_if(buffers, isExpired);
}

void RenderGraphResourcePool::ReleaseBuffer(const Ref<RHIBuffer> &buffer, RHIResourceState state)
{
    if (!buffer) return;
    for (BufferEntry &entry : buffers)
    {
        if (entry.buffer == buffer)
        {
            if (!entry.inUse) Log::Fatal("RenderGraph buffer was released more than once");
            entry.state = state;
            entry.inUse = false;
            return;
        }
    }
    Log::Fatal("RenderGraphResourcePool does not own this buffer");
}

}
