#pragma once
#include "Function/RHI/Backends/Vulkan/VulkanCommandBuffer.h"
#include "Function/RHI/Backends/Vulkan/VulkanSubmission.h"

namespace Zafkiel
{

class VulkanDevice;

class VulkanQueue
{
  public:
    VulkanQueue(VulkanDevice &device, uint32 queueFamilyIndex);

    vk::raii::Queue &GetHandle() { return handle; }
  
    uint32 GetQueueFamilyIndex() const { return queueFamilyIndex; }
  
    Scope<VulkanCommandPool> AcquireCommandPool();
  
    void ReleaseCommandPool(Scope<VulkanCommandPool> pool);

    void EnqueuePayload(Scope<VulkanPayload> payload);

    RHISubmitResult SubmitPayloads();

    [[nodiscard]] RHISubmissionId GetLastSubmittedSubmission() const
    {
        return nextSubmission - 1;
    }

    [[nodiscard]] RHISubmissionId GetCompletedSubmission() const;

    void WaitForSubmission(RHISubmissionId submission) const;

  private:
    VulkanDevice &device;

    std::vector<Scope<VulkanCommandPool>> availableCommandPools;

    std::vector<Scope<VulkanPayload>> pendingSubmissionPayloads;

    uint32 queueFamilyIndex;

    vk::raii::Queue handle;

    vk::raii::Semaphore timelineSemaphore;
    RHISubmissionId nextSubmission = 1;
};

}
