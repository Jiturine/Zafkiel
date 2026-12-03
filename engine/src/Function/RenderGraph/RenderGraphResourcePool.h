#pragma once

#include "Function/RHI/RHIResources.h"

namespace Zafkiel
{

class RHICommandListImmediate;

class RenderGraphResourcePool
{
  public:
    struct TextureAllocation
    {
        Ref<RHITexture> texture;
        std::vector<RHITextureState> states;
    };

    struct BufferAllocation
    {
        Ref<RHIBuffer> buffer;
        RHIResourceState state;
    };

    TextureAllocation AcquireTexture(const RHITextureDesc &desc, RHICommandListImmediate &commandList);
    void ReleaseTexture(const Ref<RHITexture> &texture, const std::vector<RHITextureState> &states);

    BufferAllocation AcquireBuffer(const RHIBufferDesc &desc, RHICommandListImmediate &commandList);
    void ReleaseBuffer(const Ref<RHIBuffer> &buffer, RHIResourceState state);

    void OnSubmitted(RHISubmissionId submission, RHISubmissionId completedSubmission,
                     uint32 retentionSubmissions = 120);

    [[nodiscard]] uint32 GetTextureCount() const { return static_cast<uint32>(textures.size()); }
    [[nodiscard]] uint32 GetBufferCount() const { return static_cast<uint32>(buffers.size()); }

  private:
    struct TextureEntry
    {
        RHITextureDesc desc;
        Ref<RHITexture> texture;
        std::vector<RHITextureState> states;
        bool inUse = false;
        bool usedSinceSubmit = false;
        RHISubmissionId lastUseSubmission = 0;
    };

    struct BufferEntry
    {
        RHIBufferDesc desc;
        Ref<RHIBuffer> buffer;
        RHIResourceState state;
        bool inUse = false;
        bool usedSinceSubmit = false;
        RHISubmissionId lastUseSubmission = 0;
    };

    std::vector<TextureEntry> textures;
    std::vector<BufferEntry> buffers;
};

}
