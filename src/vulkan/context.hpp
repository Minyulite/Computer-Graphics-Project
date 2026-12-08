#pragma once

#include "vulkan/device_selection.hpp"
#include "vulkan/memory_tracker.hpp"

#include <atomic>
#include <iosfwd>
#include <functional>

namespace winding {

struct ValidationMessages {
    std::atomic_uint errors{0};
    std::atomic_uint warnings{0};
};

struct ContextOptions {
    bool validation = true;
    std::optional<std::size_t> device_index;
    std::vector<const char*> instance_extensions;
    std::function<VkSurfaceKHR(VkInstance)> create_surface;
};

class VulkanContext {
public:
    VulkanContext(const ContextOptions& options, ValidationMessages& messages);
    ~VulkanContext();
    VulkanContext(const VulkanContext&) = delete;
    VulkanContext& operator=(const VulkanContext&) = delete;
    VulkanContext(VulkanContext&&) = delete;
    VulkanContext& operator=(VulkanContext&&) = delete;

    void print_report(std::ostream& output) const;
    VkDevice device() const noexcept { return device_; }
    VkPhysicalDevice physical_device() const noexcept { return physical_devices_[selected_]; }
    VkQueue compute_queue() const noexcept { return queue_; }
    VkSurfaceKHR surface() const noexcept { return surface_; }
    const DeviceInfo& device_info() const noexcept { return devices_[selected_]; }
    bool validation_enabled() const noexcept { return validation_; }
    MemoryTracker& memory() const noexcept { return memory_; }

private:
    void create_instance(bool validation, const std::vector<const char*>& requested_extensions);
    void inspect_devices();
    void create_device();
    void cleanup() noexcept;

    ValidationMessages& messages_;
    VkInstance instance_ = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT messenger_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
    std::vector<VkPhysicalDevice> physical_devices_;
    std::vector<DeviceInfo> devices_;
    std::size_t selected_ = 0;
    std::uint32_t loader_version_ = VK_API_VERSION_1_0;
    bool validation_ = false;
    mutable MemoryTracker memory_;
};

} // namespace winding
