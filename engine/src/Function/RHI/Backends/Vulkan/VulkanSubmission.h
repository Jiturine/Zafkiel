#pragma once
#include "Function/RHI/Backends/Vulkan/VulkanCommandBuffer.h"

namespace Zafkiel
{
enum class VulkanPayloadPhase
{
    Wait,
    Execute,
    Signal,
};

class VulkanPayload
{
  public:
    struct WaitSemaphore
    {
        vk::Semaphore semaphore;
        vk::PipelineStageFlags waitStages;
        uint64 waitValue;
    };

    struct SignalSemaphore
    {
        vk::Semaphore semaphore;
        uint64 signalValue;
    };

    VulkanPayload() : fence(nullptr) {}
    std::vector<WaitSemaphore> waitSemaphores;
    std::vector<VulkanCommandBuffer *> commandBuffers;
    std::vector<SignalSemaphore> signalSemaphores;
    vk::Fence fence;
};

}
