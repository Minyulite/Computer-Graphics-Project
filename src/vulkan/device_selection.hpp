#pragma once

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace winding {

struct ComputeQueueInfo {
    std::uint32_t family = 0;
    std::uint32_t timestamp_bits = 0;
};

// A value-only capability record, also usable by tests without a physical GPU.
struct DeviceInfo {
    std::string name;
    std::string driver;
    std::uint32_t api_version = 0;
    VkPhysicalDeviceType type = VK_PHYSICAL_DEVICE_TYPE_OTHER;
    std::uint64_t device_local_bytes = 0;
    float timestamp_period_ns = 0.0F;
    std::optional<ComputeQueueInfo> compute_queue;

    bool acceleration_structure_extension = false;
    bool ray_query_extension = false;
    bool deferred_host_operations_extension = false;
    bool acceleration_structure = false;
    bool ray_query = false;
    bool buffer_device_address = false;
    bool synchronization2 = false;
    bool shader_float64 = false;
    bool requires_presentation = false;
    bool swapchain_extension = false;
    bool presentation_queue = false;
};

std::vector<std::string> rejection_reasons(const DeviceInfo& device);
std::size_t select_device(std::span<const DeviceInfo> devices,
                          std::optional<std::size_t> requested = std::nullopt);
std::string api_version_string(std::uint32_t version);

} // namespace winding
