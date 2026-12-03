#pragma once
#include <vulkan/vulkan_raii.hpp>
#include "Function/RHI/RHIResources.h"

namespace Zafkiel
{

class VulkanDevice;
class VulkanShader;
class VulkanBuffer;
class VulkanTexture;
class VulkanTextureBase;

struct VulkanDescriptorSetKey
{
    uint64 shader = 0;
    std::vector<uint64> buffers;
    std::vector<std::pair<uint64, uint64>> images;

    bool operator==(const VulkanDescriptorSetKey &) const = default;
};

struct VulkanDescriptorSetKeyHash
{
    size_t operator()(const VulkanDescriptorSetKey &key) const;
};

struct VulkanDescriptorSetResult
{
    vk::DescriptorSet descriptorSet;
    bool needsUpdate = false;
};

VulkanDescriptorSetKey MakeDescriptorSetKey(VulkanShader *shader,
    const std::vector<std::optional<VulkanBuffer *>> &bufferInfos,
    const std::vector<std::optional<VulkanTextureBase *>> &imageInfos);

class VulkanDescriptorManager final
{
  public:
    VulkanDescriptorManager(VulkanDevice &device);

    vk::raii::DescriptorPool &GetDescriptorPool() { return descriptorPools.back(); }

    vk::raii::DescriptorSetLayout &GetOrCreateDescriptorSetLayout(VulkanShader *shader);

    VulkanDescriptorSetResult GetOrCreateDescriptorSet(
        VulkanShader *shader,
        const std::vector<std::optional<VulkanBuffer *>> &bufferInfos,
        const std::vector<std::optional<VulkanTextureBase *>> &imageInfos);

    void ClearCache();

    void OnSubmitted(RHISubmissionId submission);

    void Collect(RHISubmissionId completedSubmission);

  private:
    vk::raii::DescriptorPool CreateDescriptorPool();

    vk::raii::DescriptorSet AllocateDescriptorSet(vk::raii::DescriptorSetLayout &layout);

    std::vector<vk::raii::DescriptorPool> descriptorPools;

    std::unordered_map<uint64, std::optional<vk::raii::DescriptorSetLayout>> descriptorSetLayouts;

    struct DescriptorSetEntry
    {
        std::optional<vk::raii::DescriptorSet> descriptorSet;
        std::vector<Ref<RHIBuffer>> buffers;
        std::vector<Ref<RHITexture>> images;
        RHISubmissionId lastUseSubmission = 0;
        bool pendingUse = false;
        bool retired = false;
    };

    std::unordered_map<VulkanDescriptorSetKey, DescriptorSetEntry, VulkanDescriptorSetKeyHash> descriptorSetCache;

    VulkanDevice &device;
};

}
