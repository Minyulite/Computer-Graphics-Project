#include "vulkan/buffer.hpp"
#include "vulkan/check.hpp"

#include <bit>
#include <optional>
#include <cstring>

namespace winding {

Buffer::Buffer(const VulkanContext& context, VkDeviceSize bytes, VkBufferUsageFlags usage,
               VkMemoryPropertyFlags required, VkMemoryPropertyFlags preferred,MemoryKind kind)
    : device_(context.device()), bytes_(bytes), usage_(usage),tracker_(&context.memory()),kind_(kind) {
    if (bytes == 0) throw std::runtime_error("Cannot allocate an empty Vulkan buffer.");
    try {
        VkBufferCreateInfo create{};
        create.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        create.size = bytes;
        create.usage = usage;
        create.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        check_result(vkCreateBuffer(device_, &create, nullptr, &buffer_), "vkCreateBuffer");

        VkMemoryRequirements requirements{};
        vkGetBufferMemoryRequirements(device_, buffer_, &requirements);
        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceMemoryProperties(context.physical_device(), &memory);
        std::optional<std::uint32_t> chosen;
        int best_score = -1;
        for (std::uint32_t i = 0; i < memory.memoryTypeCount; ++i) {
            const auto flags = memory.memoryTypes[i].propertyFlags;
            if (!(requirements.memoryTypeBits & (std::uint32_t{1} << i)) || (flags & required) != required) continue;
            const auto score = std::popcount(flags & preferred);
            if (score > best_score) { chosen = i; best_score = score; }
        }
        if (!chosen) throw std::runtime_error("No Vulkan memory type meets the buffer's requirements.");
        properties_ = memory.memoryTypes[*chosen].propertyFlags;
        VkMemoryAllocateInfo allocation{};
        allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocation.allocationSize = requirements.size;
        allocation.memoryTypeIndex = *chosen;
        VkMemoryAllocateFlagsInfo address_flags{};
        address_flags.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO;
        address_flags.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
        if (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) allocation.pNext = &address_flags;
        check_result(vkAllocateMemory(device_, &allocation, nullptr, &memory_), "vkAllocateMemory");
        allocated_=requirements.size; tracker_->allocate(allocated_,(properties_&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)!=0,kind_);
        check_result(vkBindBufferMemory(device_, buffer_, memory_, 0), "vkBindBufferMemory");
    } catch (...) {
        cleanup();
        throw;
    }
}

Buffer::~Buffer() { cleanup(); }

VkDeviceAddress Buffer::device_address() const {
    if (!(usage_ & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)) throw std::runtime_error("Buffer was not created for device addressing.");
    VkBufferDeviceAddressInfo info{};
    info.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
    info.buffer = buffer_;
    const auto address = vkGetBufferDeviceAddress(device_, &info);
    if (!address) throw std::runtime_error("Buffer device address is null.");
    return address;
}

void Buffer::write_bytes(std::span<const std::byte> data, VkDeviceSize offset) {
    if (!(properties_ & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) throw std::runtime_error("Upload memory is not host-visible.");
    if (offset > bytes_ || data.size() > bytes_ - offset) throw std::out_of_range("Upload exceeds buffer size.");
    if (!mapped_) check_result(vkMapMemory(device_, memory_, 0, VK_WHOLE_SIZE, 0, &mapped_), "vkMapMemory(upload)");
    std::memcpy(static_cast<std::byte*>(mapped_) + offset, data.data(), data.size());
    if (!coherent()) {
        VkMappedMemoryRange range{};
        range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
        range.memory = memory_; range.size = VK_WHOLE_SIZE;
        check_result(vkFlushMappedMemoryRanges(device_, 1, &range), "vkFlushMappedMemoryRanges");
    }
}

const void* Buffer::map_for_read() {
    if (!(properties_ & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) throw std::runtime_error("Buffer memory is not host-visible.");
    if (!mapped_) check_result(vkMapMemory(device_, memory_, 0, VK_WHOLE_SIZE, 0, &mapped_), "vkMapMemory");
    if (!coherent()) {
        // The caller must have waited for GPU completion. Mapping and invalidating
        // the whole allocation also satisfies nonCoherentAtomSize alignment rules.
        VkMappedMemoryRange range{};
        range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
        range.memory = memory_;
        range.offset = 0;
        range.size = VK_WHOLE_SIZE;
        check_result(vkInvalidateMappedMemoryRanges(device_, 1, &range), "vkInvalidateMappedMemoryRanges");
    }
    return mapped_;
}

void Buffer::cleanup() noexcept {
    if (mapped_) { vkUnmapMemory(device_, memory_); mapped_ = nullptr; }
    if (buffer_) { vkDestroyBuffer(device_, buffer_, nullptr); buffer_ = VK_NULL_HANDLE; }
    if (memory_) {
        vkFreeMemory(device_, memory_, nullptr); memory_ = VK_NULL_HANDLE;
        tracker_->release(allocated_,(properties_&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)!=0,kind_); allocated_=0;
    }
}

} // namespace winding
