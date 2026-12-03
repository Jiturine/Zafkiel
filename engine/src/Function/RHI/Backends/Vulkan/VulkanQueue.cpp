#include "Function/RHI/Backends/Vulkan/VulkanQueue.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"

namespace Zafkiel 
{

VulkanQueue::VulkanQueue(VulkanDevice &device, uint32 queueFamilyIndex)
    : queueFamilyIndex(queueFamilyIndex), device(device), handle(nullptr), timelineSemaphore(nullptr)
{
    handle = device.GetHandle().getQueue(queueFamilyIndex, 0);

    vk::SemaphoreTypeCreateInfo typeInfo;
    typeInfo.setSemaphoreType(vk::SemaphoreType::eTimeline)
            .setInitialValue(0);
    vk::SemaphoreCreateInfo createInfo;
    createInfo.setPNext(&typeInfo);
    timelineSemaphore = device.GetHandle().createSemaphore(createInfo);
}

Scope<VulkanCommandPool> VulkanQueue::AcquireCommandPool()
{
	if (availableCommandPools.empty() == false)
	{
		auto commandPool = MoveTemp(availableCommandPools.back());
        availableCommandPools.pop_back();
        return commandPool;
	}
	return CreateScope<VulkanCommandPool>(device, *this);
}

void VulkanQueue::ReleaseCommandPool(Scope<VulkanCommandPool> pool)
{
    if (&pool->GetQueue() != this)
    {
        Log::Error("Cannot release a Vulkan command pool to a different queue");
        return;
    }
	availableCommandPools.push_back(MoveTemp(pool));
}

void VulkanQueue::EnqueuePayload(Scope<VulkanPayload> payload)
{
    pendingSubmissionPayloads.push_back(MoveTemp(payload));
}

RHISubmitResult VulkanQueue::SubmitPayloads()
{
    RHISubmissionId lastSubmission = GetLastSubmittedSubmission();
    for (auto &payload : pendingSubmissionPayloads)
    {
        const RHISubmissionId submission = nextSubmission++;
        vk::SubmitInfo submitInfo;
        std::vector<vk::CommandBuffer> cmdBufs;
        for (auto cmdBuf : payload->commandBuffers)
        {
            cmdBufs.push_back(*cmdBuf->GetHandle());
            cmdBuf->SetSubmitted(submission);
        }
        std::vector<vk::Semaphore> waitSemaphores;
        std::vector<vk::PipelineStageFlags> waitStages;
        std::vector<uint64> waitValues;
        waitSemaphores.reserve(payload->waitSemaphores.size());
        waitStages.reserve(payload->waitSemaphores.size());
        waitValues.reserve(payload->waitSemaphores.size());
        for (const auto &wait : payload->waitSemaphores)
        {
            waitSemaphores.push_back(wait.semaphore);
            waitStages.push_back(wait.waitStages);
            waitValues.push_back(wait.waitValue);
        }

        std::vector<vk::Semaphore> signalSemaphores;
        std::vector<uint64> signalValues;
        signalSemaphores.reserve(payload->signalSemaphores.size() + 1);
        signalValues.reserve(payload->signalSemaphores.size() + 1);
        for (const auto &signal : payload->signalSemaphores)
        {
            signalSemaphores.push_back(signal.semaphore);
            signalValues.push_back(signal.signalValue);
        }
        // 队列完成进度有独立的追踪信号量，不依赖调用方请求触发的信号量。
        signalSemaphores.push_back(*timelineSemaphore);
        signalValues.push_back(submission);

        vk::TimelineSemaphoreSubmitInfo timelineInfo;
        timelineInfo.setWaitSemaphoreValues(waitValues)
                    .setSignalSemaphoreValues(signalValues);

        submitInfo.setPNext(&timelineInfo)
                  .setCommandBuffers(cmdBufs)
                  .setWaitSemaphores(waitSemaphores)
                  .setWaitDstStageMask(waitStages)
                  .setSignalSemaphores(signalSemaphores);

        handle.submit(submitInfo, payload->fence);
        lastSubmission = submission;
    }
    pendingSubmissionPayloads.clear();
    return {lastSubmission};
}

RHISubmissionId VulkanQueue::GetCompletedSubmission() const
{
    return timelineSemaphore.getCounterValue();
}

void VulkanQueue::WaitForSubmission(RHISubmissionId submission) const
{
    if (submission == 0 || GetCompletedSubmission() >= submission) return;

    const vk::Semaphore semaphore = *timelineSemaphore;
    vk::SemaphoreWaitInfo waitInfo;
    waitInfo.setSemaphores(semaphore)
            .setValues(submission);
    const vk::Result result = device.GetHandle().waitSemaphores(waitInfo, std::numeric_limits<uint64>::max());
    if (result != vk::Result::eSuccess)
        Log::Fatal("Failed to wait for Vulkan queue submission");
}

}
