#include "vulkan/device_selection.hpp"

#include <sstream>
#include <stdexcept>
#include <tuple>

namespace winding {

std::string api_version_string(std::uint32_t version) {
    return std::to_string(VK_API_VERSION_MAJOR(version)) + "." +
           std::to_string(VK_API_VERSION_MINOR(version)) + "." +
           std::to_string(VK_API_VERSION_PATCH(version));
}

std::vector<std::string> rejection_reasons(const DeviceInfo& device) {
    std::vector<std::string> reasons;
    if (VK_API_VERSION_VARIANT(device.api_version) != 0 || device.api_version < VK_API_VERSION_1_3) {
        reasons.emplace_back("Vulkan 1.3 or newer is required");
    }
    if (!device.acceleration_structure_extension) reasons.emplace_back("missing VK_KHR_acceleration_structure");
    if (!device.ray_query_extension) reasons.emplace_back("missing VK_KHR_ray_query");
    if (!device.deferred_host_operations_extension) reasons.emplace_back("missing VK_KHR_deferred_host_operations");
    if (!device.acceleration_structure) reasons.emplace_back("accelerationStructure feature is unavailable");
    if (!device.ray_query) reasons.emplace_back("rayQuery feature is unavailable");
    if (!device.buffer_device_address) reasons.emplace_back("bufferDeviceAddress feature is unavailable");
    if (!device.synchronization2) reasons.emplace_back("synchronization2 feature is unavailable");
    if (device.requires_presentation && !device.swapchain_extension) reasons.emplace_back("missing VK_KHR_swapchain");
    if (device.requires_presentation && !device.presentation_queue) reasons.emplace_back("no graphics+compute queue can present to this window");
    if (!device.compute_queue) {
        reasons.emplace_back("no compute queue family");
    } else if (device.compute_queue->timestamp_bits == 0 || device.timestamp_period_ns <= 0.0F) {
        reasons.emplace_back("selected compute queue does not support GPU timestamps");
    }
    // FP64 is useful for reference evaluation, but is not a requirement of the FP32 methods.
    return reasons;
}

namespace {
std::string describe_rejection(std::size_t index, const DeviceInfo& device) {
    std::ostringstream message;
    message << "GPU [" << index << "] " << device.name << ':';
    for (const auto& reason : rejection_reasons(device)) message << "\n  - " << reason;
    return message.str();
}

auto preference(const DeviceInfo& device) {
    const int type_rank = device.type == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 :
                          device.type == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0;
    return std::tuple{type_rank, device.shader_float64, device.device_local_bytes};
}
} // namespace

std::size_t select_device(std::span<const DeviceInfo> devices, std::optional<std::size_t> requested) {
    if (requested) {
        if (*requested >= devices.size()) throw std::runtime_error("Requested GPU index is out of range.");
        if (!rejection_reasons(devices[*requested]).empty()) {
            throw std::runtime_error("Requested GPU is unsuitable:\n" + describe_rejection(*requested, devices[*requested]));
        }
        return *requested;
    }

    std::optional<std::size_t> best;
    for (std::size_t i = 0; i < devices.size(); ++i) {
        if (rejection_reasons(devices[i]).empty() && (!best || preference(devices[i]) > preference(devices[*best]))) {
            best = i;
        }
    }
    if (best) return *best;

    std::string message = "No GPU meets the project's Vulkan requirements.";
    if (devices.empty()) message += " The Vulkan loader reported no physical devices.";
    for (std::size_t i = 0; i < devices.size(); ++i) message += "\n" + describe_rejection(i, devices[i]);
    throw std::runtime_error(message);
}

} // namespace winding
