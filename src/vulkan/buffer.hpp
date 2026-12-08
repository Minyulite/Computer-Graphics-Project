#pragma once

#include "vulkan/context.hpp"
#include <span>
#include <cstddef>

namespace winding {

// Dedicated allocations keep this first compute checkpoint easy to inspect.
// An allocator can replace this strategy when real workloads need many buffers.
class Buffer {
public:
    Buffer(const VulkanContext& context, VkDeviceSize bytes, VkBufferUsageFlags usage,
           VkMemoryPropertyFlags required, VkMemoryPropertyFlags preferred = 0,MemoryKind kind=MemoryKind::working);
    ~Buffer();
    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;
    Buffer(Buffer&&) = delete;
    Buffer& operator=(Buffer&&) = delete;

    VkBuffer handle() const noexcept { return buffer_; }
    VkDeviceSize size() const noexcept { return bytes_; }
    bool coherent() const noexcept { return (properties_ & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0; }
    VkDeviceAddress device_address() const;
    const void* map_for_read();
    void write_bytes(std::span<const std::byte> data, VkDeviceSize offset = 0);

private:
    void cleanup() noexcept;
    VkDevice device_ = VK_NULL_HANDLE;
    VkBuffer buffer_ = VK_NULL_HANDLE;
    VkDeviceMemory memory_ = VK_NULL_HANDLE;
    VkDeviceSize bytes_ = 0;
    VkMemoryPropertyFlags properties_ = 0;
    VkBufferUsageFlags usage_ = 0;
    void* mapped_ = nullptr;
    MemoryTracker* tracker_=nullptr;
    MemoryKind kind_=MemoryKind::working;
    VkDeviceSize allocated_=0;
};

} // namespace winding
