#include "Function/RHI/Backends/Vulkan/VulkanBuffer.h"
#include "Function/RHI/Backends/Vulkan/VulkanDevice.h"
#include "Function/RHI/Backends/Vulkan/VulkanCommandList.h"

namespace Zafkiel 
{

namespace
{
RHIResourceState GetBufferReadyState(BufferUsageFlags usages)
{
    RHIResourceState state;
    if (EnumHasAnyFlags(usages, BufferUsageFlags::VertexBuffer))
    {
        state.stages |= RHIPipelineStage::VertexInput;
        state.access |= RHIAccessFlags::VertexAttributeRead;
    }
    if (EnumHasAnyFlags(usages, BufferUsageFlags::IndexBuffer))
    {
        state.stages |= RHIPipelineStage::VertexInput;
        state.access |= RHIAccessFlags::IndexRead;
    }
    if (EnumHasAnyFlags(usages, BufferUsageFlags::UniformBuffer))
    {
        state.stages |= RHIPipelineStage::VertexShader | RHIPipelineStage::FragmentShader | RHIPipelineStage::ComputeShader;
        state.access |= RHIAccessFlags::UniformRead;
    }
    if (EnumHasAnyFlags(usages, BufferUsageFlags::StorageBuffer))
    {
        state.stages |= RHIPipelineStage::VertexShader | RHIPipelineStage::FragmentShader | RHIPipelineStage::ComputeShader;
        state.access |= RHIAccessFlags::ShaderRead | RHIAccessFlags::ShaderWrite;
    }
    if (EnumHasAnyFlags(usages, BufferUsageFlags::IndirectBuffer))
    {
        state.stages |= RHIPipelineStage::DrawIndirect;
        state.access |= RHIAccessFlags::IndirectCommandRead;
    }
    if (state.stages == RHIPipelineStage::None)
        state.stages = RHIPipelineStage::AllCommands;
    return state;
}
}

InternalVulkanBuffer::InternalVulkanBuffer(const InternalVulkanBufferDesc& desc, VulkanDevice &device)
    : buffer(nullptr), memory(nullptr), size(desc.size)
{
    // 创建 Buffer
    vk::BufferCreateInfo createInfo;
    createInfo.setSize(desc.size)
              .setUsage(desc.usage)
              .setSharingMode(vk::SharingMode::eExclusive);

    buffer = device.GetHandle().createBuffer(createInfo);

    // 查询内存类型
    auto requirements = buffer.getMemoryRequirements();
    memorySize = requirements.size;
    uint32 memoryTypeIndex = 0;

    auto properties = device.GetPhysicalHandle().getMemoryProperties();
    bool foundMemoryType = false;
    for (size_t i = 0; i < properties.memoryTypeCount; i++)
    {
        const vk::MemoryPropertyFlags available = properties.memoryTypes[i].propertyFlags;
        if (((1u << i) & requirements.memoryTypeBits) && (available & desc.property) == desc.property)
        {
            memoryTypeIndex = i;
            foundMemoryType = true;
            break;
        }
    }
    if (!foundMemoryType)
        Log::Fatal("No Vulkan memory type satisfies all requested buffer properties");
    
    // 分配内存
    vk::MemoryAllocateInfo allocInfo;
    allocInfo.setMemoryTypeIndex(memoryTypeIndex)
             .setAllocationSize(memorySize);
    memory = device.GetHandle().allocateMemory(allocInfo);

    // 绑定内存到Buffer
    buffer.bindMemory(memory, 0);
}

VulkanBuffer::VulkanBuffer(const RHIBufferDesc &desc, RHICommandList &cmdList, VulkanDevice &device, const void *data) // TODO: data改成Buffer类
    : device(device), RHIBuffer(desc)
{
    vk::BufferUsageFlags vkBufferUsage;
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::VertexBuffer))
    {
        vkBufferUsage |= vk::BufferUsageFlagBits::eVertexBuffer;
    }
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::IndexBuffer))
    {
        vkBufferUsage |= vk::BufferUsageFlagBits::eIndexBuffer;
    }
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::UniformBuffer))
    {
        vkBufferUsage |= vk::BufferUsageFlagBits::eUniformBuffer;
    }
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::StorageBuffer))
        vkBufferUsage |= vk::BufferUsageFlagBits::eStorageBuffer;
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::IndirectBuffer))
        vkBufferUsage |= vk::BufferUsageFlagBits::eIndirectBuffer;
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::CopySource))
        vkBufferUsage |= vk::BufferUsageFlagBits::eTransferSrc;
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::CopyDestination))
        vkBufferUsage |= vk::BufferUsageFlagBits::eTransferDst;
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::CPUAccessible))
    {
        vkBufferUsage |= vk::BufferUsageFlagBits::eTransferSrc | vk::BufferUsageFlagBits::eTransferDst;
    }
    
    vk::MemoryPropertyFlags vkMemoryProperty;
    
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::Dynamic))
    {
        vkMemoryProperty |= vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent;
    }
    else if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::Static))
    {
        vkMemoryProperty |= vk::MemoryPropertyFlagBits::eDeviceLocal;
        vkBufferUsage |= vk::BufferUsageFlagBits::eTransferDst;
    }
    else Log::Fatal("Vulkan buffer must be Static or Dynamic");

    InternalVulkanBufferDesc deviceBufferDesc
    {
        .size = desc.size,
        .usage = vkBufferUsage,
        .property = vkMemoryProperty,
    };

    buffer = CreateScope<InternalVulkanBuffer>(deviceBufferDesc, device);

    if (data)
    {
        Write(cmdList, Buffer(static_cast<const uint8*>(data), desc.size));
    }
}

void VulkanBuffer::Write(RHICommandList &cmdList, Buffer data)
{
    if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::Static))
    {
        InternalVulkanBufferDesc stagingBufferDesc
        {
            .size = data.Size<uint8>(),
            .usage = vk::BufferUsageFlagBits::eTransferSrc,
            .property = vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent
        };
        auto stagingBuffer = CreateScope<InternalVulkanBuffer>(stagingBufferDesc, device);

        void *ptr = stagingBuffer->memory.mapMemory(0, data.Size<uint8>());
        memcpy(ptr, data.Data<uint8>(), data.Size<uint8>());
        stagingBuffer->memory.unmapMemory();

        // 直接执行命令，不使用lambda，避免生命周期问题
        auto gfxContext = static_cast<VulkanGraphicsContext *>(cmdList.GetGraphicsContext());
        auto cmdBuf = gfxContext->GetCommandBuffer();

        const RHIResourceState transferWriteState{
            RHIPipelineStage::Transfer,
            RHIAccessFlags::TransferWrite
        };
        gfxContext->ResourceBarrier({}, {RHIBufferBarrier{
            this,
            {RHIPipelineStage::TopOfPipeline, RHIAccessFlags::None},
            transferWriteState
        }});

        vk::BufferCopy region;
        region.setSize(data.Size<uint8>())
            .setSrcOffset(0)
            .setDstOffset(0);
        cmdBuf->GetHandle().copyBuffer(stagingBuffer->buffer, buffer->buffer, region);

        gfxContext->ResourceBarrier({}, {RHIBufferBarrier{
            this,
            transferWriteState,
            GetBufferReadyState(desc.usages)
        }});

        // stagingBuffer在这里析构，但命令已经提交到GPU
        // SubmitAndWaitIdle会等待GPU完成执行
        cmdList.SubmitAndWaitIdle();
    }
    else if (EnumHasAnyFlags(desc.usages, BufferUsageFlags::Dynamic))
    {
        void *ptr = buffer->memory.mapMemory(0, data.Size<uint8>());
        memcpy(ptr, data.Data<uint8>(), data.Size<uint8>());
        buffer->memory.unmapMemory();
    }
    else Log::Error("Vulkan buffer has no writable memory strategy");
}

ScopedBuffer VulkanBuffer::Read(uint32 offset, uint32 size)
{
    if (!EnumHasAnyFlags(desc.usages, BufferUsageFlags::CPUAccessible) ||
        !EnumHasAnyFlags(desc.usages, BufferUsageFlags::Dynamic))
        Log::Fatal("Vulkan buffer read requires host-visible dynamic memory");

    ScopedBuffer result(size);
    const void *mapped = buffer->memory.mapMemory(offset, size);
    memcpy(result.Data<uint8>(), mapped, size);
    buffer->memory.unmapMemory();
    return result;
}

}
