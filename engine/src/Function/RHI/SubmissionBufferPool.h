#pragma once

#include "Function/RHI/RHIResources.h"

namespace Zafkiel
{

class SubmissionBufferPool
{
  public:
    explicit SubmissionBufferPool(RHIBufferDesc desc) : desc(desc) {}

    Ref<RHIBuffer> Acquire();
    void OnSubmitted(RHISubmissionId submission);

    size_t GetBufferCount() const { return entries.size(); }

  private:
    struct Entry
    {
        Ref<RHIBuffer> buffer;
        RHISubmissionId lastUseSubmission = 0;
        bool pendingUse = false;
    };

    RHIBufferDesc desc;
    std::vector<Entry> entries;
};

}
