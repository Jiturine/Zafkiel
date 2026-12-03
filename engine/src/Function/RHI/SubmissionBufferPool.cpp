#include "Function/RHI/SubmissionBufferPool.h"

#include "Function/RHI/RHI.h"
#include "Function/RHI/RHICommandList.h"

namespace Zafkiel
{

Ref<RHIBuffer> SubmissionBufferPool::Acquire()
{
    const RHISubmissionId completedSubmission = GlobalRHI->GetCompletedSubmission();
    for (Entry &entry : entries)
    {
        if (!entry.pendingUse && entry.lastUseSubmission <= completedSubmission)
        {
            entry.pendingUse = true;
            return entry.buffer;
        }
    }

    Entry &entry = entries.emplace_back();
    entry.buffer = GlobalRHICmdList->CreateBuffer(desc);
    entry.pendingUse = true;
    return entry.buffer;
}

void SubmissionBufferPool::OnSubmitted(RHISubmissionId submission)
{
    if (submission == 0)
        return;

    for (Entry &entry : entries)
    {
        if (!entry.pendingUse)
            continue;
        entry.pendingUse = false;
        entry.lastUseSubmission = submission;
    }
}

}
