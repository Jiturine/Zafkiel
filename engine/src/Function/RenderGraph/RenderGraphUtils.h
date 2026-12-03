#pragma once

#include "Function/RenderGraph/RenderGraph.h"

#include <deque>

namespace Zafkiel
{

// 持有异步纹理读回所需的 CPU 可见暂存缓冲区。
// EnqueueCopy 只向图中添加拷贝任务；包含该任务的 GPU 提交完成后，
// CPU 才能读取结果。
class RenderGraphTextureReadback
{
  public:
    struct Result
    {
        uint64 userToken = 0;
        ScopedBuffer data;
    };

    explicit RenderGraphTextureReadback(std::string name);

    void EnqueueCopy(RenderGraph &graph, RenderGraphTextureHandle source,
                     const RHITextureToBufferCopyRegion &region, uint32 byteSize,
                     uint64 userToken = 0);
    void OnSubmitted(RHISubmissionId submission);
    std::vector<Result> PollCompleted();

    [[nodiscard]] bool HasPendingRequests() const { return !pendingRequests.empty(); }

  private:
    struct PendingRequest
    {
        uint64 userToken = 0;
        Ref<RHIBuffer> buffer;
        RHISubmissionId submission = 0;
        uint32 byteSize = 0;
    };

    std::string name;
    uint64 nextResourceId = 1;
    std::deque<PendingRequest> pendingRequests;
    std::vector<Ref<RHIBuffer>> availableBuffers;
};

// 用途类似 UE 的 AddEnqueueCopyPass：将源纹理声明为 CopySource，
// 暂存缓冲区声明为 CopyDestination，执行时只录制拷贝命令。
RenderGraphPassHandle AddEnqueueCopyPass(
    RenderGraph &graph, std::string name, RenderGraphTextureHandle source,
    RenderGraphBufferHandle destination, const RHITextureToBufferCopyRegion &region);

}
