#include "Function/RenderGraph/RenderGraphUtils.h"

#include "Function/RHI/RHI.h"

namespace Zafkiel
{

RenderGraphPassHandle AddEnqueueCopyPass(
    RenderGraph &graph, std::string name, RenderGraphTextureHandle source,
    RenderGraphBufferHandle destination, const RHITextureToBufferCopyRegion &region)
{
    if (!source || !destination)
        Log::Fatal("RenderGraph readback pass requires valid resource handles");
    if (region.width == 0 || region.height == 0)
        Log::Fatal("RenderGraph readback region must be non-empty");

    return graph.AddPass(MoveTemp(name),
        [source, destination](RenderGraph &rg)
        {
            rg.Read(source, RenderGraphTextureUsage::CopySource);
            rg.Write(destination, RenderGraphBufferUsage::CopyDestination);
            // CPU 读取结果发生在图外，因此把拷贝明确标为副作用，
            // 即使以后图的输出发生变化，这个 Pass 也不能被裁剪。
            rg.SetSideEffect();
        },
        [source, destination, region](RenderGraph &rg)
        {
            rg.GetCommandList().CopyTextureToBuffer(
                rg.GetTexture(source), rg.GetBuffer(destination), region);
        });
}

RenderGraphTextureReadback::RenderGraphTextureReadback(std::string inName)
    : name(MoveTemp(inName))
{
    if (name.empty())
        Log::Fatal("RenderGraph texture readback name cannot be empty");
}

void RenderGraphTextureReadback::EnqueueCopy(
    RenderGraph &graph, RenderGraphTextureHandle source,
    const RHITextureToBufferCopyRegion &region, uint32 byteSize, uint64 userToken)
{
    if (byteSize == 0)
        Log::Fatal("RenderGraph texture readback size must be non-zero");

    Ref<RHIBuffer> buffer;
    const auto reusable = std::find_if(availableBuffers.begin(), availableBuffers.end(),
        [byteSize](const Ref<RHIBuffer> &candidate) { return candidate->GetSize() >= byteSize; });
    if (reusable != availableBuffers.end())
    {
        buffer = MoveTemp(*reusable);
        availableBuffers.erase(reusable);
    }
    else
    {
        buffer = GlobalRHICmdList->CreateBuffer({
            .size = byteSize,
            .usages = BufferUsageFlags::Dynamic | BufferUsageFlags::CPUAccessible |
                      BufferUsageFlags::CopyDestination,
        });
    }
    const uint64 resourceId = nextResourceId++;
    const RenderGraphBufferHandle destination = graph.ImportBuffer(
        std::format("{}.Buffer{}", name, resourceId), buffer,
        RHIResourceState::HostRead(), RHIResourceState::HostRead());

    AddEnqueueCopyPass(graph, std::format("{}::EnqueueCopy", name), source, destination, region);
    pendingRequests.push_back({userToken, MoveTemp(buffer), 0, byteSize});
}

void RenderGraphTextureReadback::OnSubmitted(RHISubmissionId submission)
{
    if (submission == 0)
        Log::Fatal("RenderGraph texture readback requires a valid submission");
    for (PendingRequest &request : pendingRequests)
        if (request.submission == 0)
            request.submission = submission;
}

std::vector<RenderGraphTextureReadback::Result> RenderGraphTextureReadback::PollCompleted()
{
    std::vector<Result> results;
    const RHISubmissionId completedSubmission = GlobalRHI->GetCompletedSubmission();
    while (!pendingRequests.empty())
    {
        PendingRequest &request = pendingRequests.front();
        if (request.submission == 0 || request.submission > completedSubmission)
            break;
        results.push_back({
            request.userToken,
            GlobalRHICmdList->ReadBuffer(request.buffer.get(), 0, request.byteSize),
        });
        availableBuffers.push_back(MoveTemp(request.buffer));
        pendingRequests.pop_front();
    }
    return results;
}

}
