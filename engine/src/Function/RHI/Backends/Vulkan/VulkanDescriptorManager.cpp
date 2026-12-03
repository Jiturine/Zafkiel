#include "Function/RHI/Backends/Vulkan/VulkanDescriptorManager.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Function/RHI/Backends/Vulkan/VulkanBuffer.h"

namespace Zafkiel 
{
VulkanDescriptorManager::VulkanDescriptorManager(VulkanDevice &device)
    : device(device)
{
    descriptorPools.push_back(CreateDescriptorPool());
}

vk::raii::DescriptorPool VulkanDescriptorManager::CreateDescriptorPool()
{
    vk::DescriptorPoolCreateInfo descriptorPoolCreateInfo;
    constexpr uint32 descriptorCount = 4096, maxSets = 256;
    
    std::vector<vk::DescriptorPoolSize> poolSizes(11);

    poolSizes[0].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eSampler);
    poolSizes[1].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eCombinedImageSampler);
    poolSizes[2].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eStorageImage);
    poolSizes[3].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eUniformTexelBuffer);
    poolSizes[4].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eStorageTexelBuffer);
    poolSizes[5].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eUniformBuffer);
    poolSizes[6].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eStorageBuffer);
    poolSizes[7].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eUniformBufferDynamic);
    poolSizes[8].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eStorageBufferDynamic);
    poolSizes[9].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eInputAttachment);
    poolSizes[10].setDescriptorCount(descriptorCount).setType(vk::DescriptorType::eSampledImage);
    
    descriptorPoolCreateInfo.setMaxSets(maxSets)
                            .setPoolSizes(poolSizes)
                            .setFlags(vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet);

    return device.GetHandle().createDescriptorPool(descriptorPoolCreateInfo);
}

VulkanDescriptorSetKey MakeDescriptorSetKey(VulkanShader *shader,
    const std::vector<std::optional<VulkanBuffer *>> &bufferInfos,
    const std::vector<std::optional<VulkanTextureBase *>> &imageInfos)
{
    VulkanDescriptorSetKey key;
    key.shader = shader->GetShaderId();
    key.buffers.reserve(bufferInfos.size());
    for (const auto &bufferInfo : bufferInfos)
    {
        const VkBuffer buffer = bufferInfo.has_value() ? *bufferInfo.value()->GetBuffer() : VK_NULL_HANDLE;
        key.buffers.push_back(reinterpret_cast<uint64>(buffer));
    }

    key.images.reserve(imageInfos.size());
    for (const auto &imageInfo : imageInfos)
    {
        if (imageInfo.has_value())
        {
            const VkImageView imageView = *imageInfo.value()->GetImageView();
            const VkSampler sampler = *imageInfo.value()->GetSampler();
            key.images.emplace_back(
                reinterpret_cast<uint64>(imageView), reinterpret_cast<uint64>(sampler));
        }
        else
            key.images.emplace_back(0, 0);
    }

    return key;
}

size_t VulkanDescriptorSetKeyHash::operator()(const VulkanDescriptorSetKey &key) const
{
    size_t hash = std::hash<uint64>{}(key.shader);
    auto combine = [&hash](uint64 value)
    {
        hash ^= std::hash<uint64>{}(value) + 0x9e3779b97f4a7c15ull + (hash << 6) + (hash >> 2);
    };
    for (uint64 buffer : key.buffers)
        combine(buffer);
    for (const auto &[imageView, sampler] : key.images)
    {
        combine(imageView);
        combine(sampler);
    }
    return hash;
}

vk::raii::DescriptorSet VulkanDescriptorManager::AllocateDescriptorSet(
    vk::raii::DescriptorSetLayout &layout)
{
    VkDescriptorSet rawSet = VK_NULL_HANDLE;
    auto allocate = [&](vk::raii::DescriptorPool &pool)
    {
        vk::DescriptorSetAllocateInfo allocInfo;
        allocInfo.setDescriptorPool(*pool)
                 .setDescriptorSetCount(1)
                 .setSetLayouts(*layout);
        return device.GetHandle().getDispatcher()->vkAllocateDescriptorSets(
            static_cast<VkDevice>(*device.GetHandle()),
            reinterpret_cast<const VkDescriptorSetAllocateInfo *>(&allocInfo), &rawSet);
    };

    VkResult result = allocate(descriptorPools.back());
    if (result == VK_ERROR_OUT_OF_POOL_MEMORY || result == VK_ERROR_FRAGMENTED_POOL)
    {
        descriptorPools.push_back(CreateDescriptorPool());
        result = allocate(descriptorPools.back());
    }
    if (result != VK_SUCCESS)
        Log::Fatal("Failed allocating Vulkan descriptor set: {}", static_cast<int>(result));
    return vk::raii::DescriptorSet(device.GetHandle(), rawSet,
                                  static_cast<VkDescriptorPool>(*descriptorPools.back()));
}


vk::raii::DescriptorSetLayout &VulkanDescriptorManager::GetOrCreateDescriptorSetLayout(VulkanShader *shader)
{
    if (descriptorSetLayouts.contains(shader->GetShaderId()))
    {
        return descriptorSetLayouts.at(shader->GetShaderId()).value();
    }

    auto &SRT = shader->GetShaderResourceTable();
    auto &paramTypeInfos = SRT.resourceTypeInfos;
    std::vector<vk::DescriptorSetLayoutBinding> bindings;
    for (auto [binding, resourceTypeInfo] : std::views::enumerate(paramTypeInfos))
    {
        if (resourceTypeInfo.type->GetCategory() == ShaderReflection::ResourceTypeCategory::UniformBlock)
        {
            vk::DescriptorSetLayoutBinding layoutBinding;
            layoutBinding.setBinding(binding)
                         .setDescriptorCount(1)
                         .setDescriptorType(vk::DescriptorType::eUniformBufferDynamic)
                         .setStageFlags(vk::ShaderStageFlagBits::eAll);
            bindings.push_back(layoutBinding);
        }
        else if (resourceTypeInfo.type->GetCategory() == ShaderReflection::ResourceTypeCategory::SampledImage)
        {
            vk::DescriptorSetLayoutBinding layoutBinding;
            layoutBinding.setBinding(binding)
                         .setDescriptorCount(1)
                         .setDescriptorType(vk::DescriptorType::eCombinedImageSampler)
                         .setStageFlags(vk::ShaderStageFlagBits::eAll);
            bindings.push_back(layoutBinding);
        }
        else if (resourceTypeInfo.type->GetCategory() == ShaderReflection::ResourceTypeCategory::StorageBuffer)
        {
            vk::DescriptorSetLayoutBinding layoutBinding;
            layoutBinding.setBinding(binding).setDescriptorCount(1)
                         .setDescriptorType(vk::DescriptorType::eStorageBuffer)
                         .setStageFlags(vk::ShaderStageFlagBits::eAll);
            bindings.push_back(layoutBinding);
        }
        else if (resourceTypeInfo.type->GetCategory() == ShaderReflection::ResourceTypeCategory::StorageImage)
        {
            vk::DescriptorSetLayoutBinding layoutBinding;
            layoutBinding.setBinding(binding).setDescriptorCount(1)
                         .setDescriptorType(vk::DescriptorType::eStorageImage)
                         .setStageFlags(vk::ShaderStageFlagBits::eAll);
            bindings.push_back(layoutBinding);
        }
    }

    vk::DescriptorSetLayoutCreateInfo setLayoutCreateInfo;
    setLayoutCreateInfo.setBindings(bindings);

    auto descriptorSetLayout = device.GetHandle().createDescriptorSetLayout(setLayoutCreateInfo);

    descriptorSetLayouts[shader->GetShaderId()] = MoveTemp(descriptorSetLayout);

    return descriptorSetLayouts.at(shader->GetShaderId()).value();
}

VulkanDescriptorSetResult VulkanDescriptorManager::GetOrCreateDescriptorSet(
    VulkanShader *shader,
    const std::vector<std::optional<VulkanBuffer *>> &bufferInfos,
    const std::vector<std::optional<VulkanTextureBase *>> &imageInfos)
{
    VulkanDescriptorSetKey key = MakeDescriptorSetKey(shader, bufferInfos, imageInfos);

    if (auto found = descriptorSetCache.find(key); found != descriptorSetCache.end())
    {
        DescriptorSetEntry &entry = found->second;
        entry.pendingUse = true;
        entry.retired = false;
        return {*entry.descriptorSet.value(), false};
    }

    DescriptorSetEntry &entry = descriptorSetCache[MoveTemp(key)];
    entry.descriptorSet = AllocateDescriptorSet(GetOrCreateDescriptorSetLayout(shader));
    entry.buffers.reserve(bufferInfos.size());
    for (const auto buffer : bufferInfos)
        if (buffer) entry.buffers.emplace_back(buffer.value());
    entry.images.reserve(imageInfos.size());
    for (const auto image : imageInfos)
        if (image) entry.images.emplace_back(image.value());
    entry.pendingUse = true;

    return {*entry.descriptorSet.value(), true};
}

void VulkanDescriptorManager::ClearCache()
{
    for (auto &[key, entry] : descriptorSetCache)
        entry.retired = true;
}

void VulkanDescriptorManager::OnSubmitted(RHISubmissionId submission)
{
    if (submission == 0) return;
    for (auto &[key, entry] : descriptorSetCache)
    {
        if (!entry.pendingUse) continue;
        entry.pendingUse = false;
        entry.lastUseSubmission = submission;
    }
}

void VulkanDescriptorManager::Collect(RHISubmissionId completedSubmission)
{
    for (auto it = descriptorSetCache.begin(); it != descriptorSetCache.end();)
    {
        const DescriptorSetEntry &entry = it->second;
        if (entry.retired && !entry.pendingUse && entry.lastUseSubmission <= completedSubmission)
            it = descriptorSetCache.erase(it);
        else
            ++it;
    }

    // 不依赖经过多少帧来限制缓存大小；只有最后一次 GPU 使用已经完成的描述符集，
    // 才能按最近最少使用策略从缓存中移除。
    constexpr size_t TargetCacheSize = 64;
    while (descriptorSetCache.size() > TargetCacheSize)
    {
        auto oldest = descriptorSetCache.end();
        for (auto it = descriptorSetCache.begin(); it != descriptorSetCache.end(); ++it)
        {
            const DescriptorSetEntry &entry = it->second;
            if (entry.pendingUse || entry.lastUseSubmission > completedSubmission) continue;
            if (oldest == descriptorSetCache.end() ||
                entry.lastUseSubmission < oldest->second.lastUseSubmission)
                oldest = it;
        }
        if (oldest == descriptorSetCache.end()) break;
        descriptorSetCache.erase(oldest);
    }
}

}
