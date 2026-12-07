#pragma once

#include "vulkan/device_selection.hpp"

#include <atomic>
#include <iosfwd>

namespace winding {

struct ValidationMessages {
    std::atomic_uint errors{0};
    std::atomic_uint warnings{0};
};

struct ContextOptions {
    bool validation = true;
    std::optional<std::size_t> device_index;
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

private:
    void create_instance(bool validation);
    void inspect_devices();
    void create_device();
    void cleanup() noexcept;

    ValidationMessages& messages_;
    VkInstance instance_ = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT messenger_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue queue_ = VK_NULL_HANDLE;
    std::vector<VkPhysicalDevice> physical_devices_;
    std::vector<DeviceInfo> devices_;
    std::size_t selected_ = 0;
    std::uint32_t loader_version_ = VK_API_VERSION_1_0;
    bool validation_ = false;
};

} // namespace winding
