#include "vulkan/context.hpp"

#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>
#include <utility>

namespace winding {
namespace {

constexpr const char* validation_layer = "VK_LAYER_KHRONOS_validation";

void check(VkResult result, const char* operation) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::string(operation) + " failed (VkResult " + std::to_string(result) + ").");
    }
}

template <typename T, typename Enumerate>
std::vector<T> enumerate(Enumerate call, const char* operation) {
    for (;;) {
        std::uint32_t count = 0;
        check(call(&count, static_cast<T*>(nullptr)), operation);
        if (count == 0) return {};
        std::vector<T> values(count);
        const VkResult result = call(&count, values.data());
        if (result == VK_INCOMPLETE) continue;
        check(result, operation);
        values.resize(count);
        return values;
    }
}

std::set<std::string> instance_extensions(const char* layer = nullptr) {
    const auto extensions = enumerate<VkExtensionProperties>(
        [layer](auto* count, auto* values) { return vkEnumerateInstanceExtensionProperties(layer, count, values); },
        "vkEnumerateInstanceExtensionProperties");
    std::set<std::string> names;
    for (const auto& extension : extensions) names.emplace(extension.extensionName);
    return names;
}

VKAPI_ATTR VkBool32 VKAPI_CALL debug_callback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* data, void* user) {
    auto& messages = *static_cast<ValidationMessages*>(user);
    const bool error = (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0;
    if (error) ++messages.errors;
    else if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) ++messages.warnings;
    std::cerr << (error ? "[Vulkan error] " : "[Vulkan warning] ")
              << (data && data->pMessage ? data->pMessage : "No diagnostic text") << '\n';
    return VK_FALSE;
}

const char* yes_no(bool value) { return value ? "yes" : "no"; }

} // namespace

VulkanContext::VulkanContext(const ContextOptions& options, ValidationMessages& messages) : messages_(messages) {
    try {
        create_instance(options.validation, options.instance_extensions);
        if (options.create_surface) {
            surface_ = options.create_surface(instance_);
            if (!surface_) throw std::runtime_error("Window surface creation returned a null surface.");
        }
        inspect_devices();
        selected_ = select_device(devices_, options.device_index);
        create_device();
    } catch (...) {
        cleanup();
        throw;
    }
}

VulkanContext::~VulkanContext() { cleanup(); }

void VulkanContext::create_instance(bool validation, const std::vector<const char*>& requested_extensions) {
    check(vkEnumerateInstanceVersion(&loader_version_), "vkEnumerateInstanceVersion");
    if (loader_version_ < VK_API_VERSION_1_3) throw std::runtime_error("The Vulkan loader must support Vulkan 1.3 or newer.");

    std::vector<const char*> extensions;
    const auto global_extensions = instance_extensions();
    for (const auto* extension : requested_extensions) {
        if (!global_extensions.contains(extension)) throw std::runtime_error(std::string("Missing instance extension: ") + extension);
        if (std::none_of(extensions.begin(), extensions.end(), [extension](const char* name) { return std::string(name) == extension; })) {
            extensions.push_back(extension);
        }
    }
    const auto layers = enumerate<VkLayerProperties>(
        [](auto* count, auto* values) { return vkEnumerateInstanceLayerProperties(count, values); },
        "vkEnumerateInstanceLayerProperties");

    VkDebugUtilsMessengerCreateInfoEXT debug_info{};
    debug_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    debug_info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debug_info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                             VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debug_info.pfnUserCallback = debug_callback;
    debug_info.pUserData = &messages_;

    const VkValidationFeatureEnableEXT sync_validation = VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT;
    VkValidationFeaturesEXT validation_features{};
    validation_features.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT;
    validation_features.pNext = &debug_info;
    validation_features.enabledValidationFeatureCount = 1;
    validation_features.pEnabledValidationFeatures = &sync_validation;

    if (validation) {
        if (std::none_of(layers.begin(), layers.end(), [](const auto& layer) { return std::string(layer.layerName) == validation_layer; })) {
            throw std::runtime_error("Khronos validation layer is unavailable. Install the Vulkan SDK, or use --no-validation.");
        }
        auto available = instance_extensions();
        const auto layer_extensions = instance_extensions(validation_layer);
        available.insert(layer_extensions.begin(), layer_extensions.end());
        for (const char* extension : {VK_EXT_DEBUG_UTILS_EXTENSION_NAME, VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME}) {
            if (!available.contains(extension)) throw std::runtime_error(std::string("Validation requires ") + extension);
            extensions.push_back(extension);
        }
    }

    VkApplicationInfo application{};
    application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application.pApplicationName = "Vulkan Winding-Number Lab";
    application.applicationVersion = VK_MAKE_API_VERSION(0, 0, 1, 0);
    application.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo create{};
    create.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create.pApplicationInfo = &application;
    create.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    create.ppEnabledExtensionNames = extensions.data();
    if (validation) {
        create.enabledLayerCount = 1;
        create.ppEnabledLayerNames = &validation_layer;
        create.pNext = &validation_features;
    }
    check(vkCreateInstance(&create, nullptr, &instance_), "vkCreateInstance");
    validation_ = validation;
    if (validation_) {
        const auto make_messenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance_, "vkCreateDebugUtilsMessengerEXT"));
        if (!make_messenger) throw std::runtime_error("vkCreateDebugUtilsMessengerEXT is unavailable.");
        check(make_messenger(instance_, &debug_info, nullptr, &messenger_), "vkCreateDebugUtilsMessengerEXT");
    }
}

void VulkanContext::inspect_devices() {
    physical_devices_ = enumerate<VkPhysicalDevice>(
        [this](auto* count, auto* values) { return vkEnumeratePhysicalDevices(instance_, count, values); },
        "vkEnumeratePhysicalDevices");
    for (const auto physical : physical_devices_) {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(physical, &properties);
        DeviceInfo info;
        info.name = properties.deviceName;
        info.api_version = properties.apiVersion;
        info.type = properties.deviceType;
        info.timestamp_period_ns = properties.limits.timestampPeriod;
        info.requires_presentation = surface_ != VK_NULL_HANDLE;
        VkPhysicalDeviceFeatures core{};
        vkGetPhysicalDeviceFeatures(physical, &core);
        info.shader_float64 = core.shaderFloat64 == VK_TRUE;

        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceMemoryProperties(physical, &memory);
        for (std::uint32_t i = 0; i < memory.memoryHeapCount; ++i) {
            if (memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) info.device_local_bytes += memory.memoryHeaps[i].size;
        }

        std::uint32_t queue_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(physical, &queue_count, nullptr);
        std::vector<VkQueueFamilyProperties> queues(queue_count);
        vkGetPhysicalDeviceQueueFamilyProperties(physical, &queue_count, queues.data());
        // Prefer a graphics+compute family for the later window, while allowing compute-only devices.
        for (std::uint32_t i = 0; i < queue_count; ++i) {
            if (queues[i].queueCount == 0 || !(queues[i].queueFlags & VK_QUEUE_COMPUTE_BIT)) continue;
            if (surface_) {
                VkBool32 present = VK_FALSE;
                check(vkGetPhysicalDeviceSurfaceSupportKHR(physical, i, surface_, &present), "vkGetPhysicalDeviceSurfaceSupportKHR");
                if (!present || !(queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
                info.presentation_queue = true;
            }
            if (!info.compute_queue ||
                (info.compute_queue->timestamp_bits == 0 && queues[i].timestampValidBits > 0) ||
                (queues[i].timestampValidBits > 0 && (queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT))) {
                info.compute_queue = ComputeQueueInfo{i, queues[i].timestampValidBits};
            }
        }

        const auto extensions = enumerate<VkExtensionProperties>(
            [physical](auto* count, auto* values) { return vkEnumerateDeviceExtensionProperties(physical, nullptr, count, values); },
            "vkEnumerateDeviceExtensionProperties");
        std::set<std::string> names;
        for (const auto& extension : extensions) names.emplace(extension.extensionName);
        info.acceleration_structure_extension = names.contains(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
        info.ray_query_extension = names.contains(VK_KHR_RAY_QUERY_EXTENSION_NAME);
        info.deferred_host_operations_extension = names.contains(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
        info.swapchain_extension = names.contains(VK_KHR_SWAPCHAIN_EXTENSION_NAME);

        // Only query newer core feature structures on devices advertising that version.
        if (info.api_version >= VK_API_VERSION_1_2) {
            VkPhysicalDeviceDriverProperties driver{};
            driver.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
            VkPhysicalDeviceProperties2 properties2{};
            properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
            properties2.pNext = &driver;
            vkGetPhysicalDeviceProperties2(physical, &properties2);
            info.driver = std::string(driver.driverName) + " / " + driver.driverInfo;

            VkPhysicalDeviceRayQueryFeaturesKHR ray{};
            ray.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
            VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration{};
            acceleration.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
            VkPhysicalDeviceVulkan13Features features13{};
            features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
            VkPhysicalDeviceVulkan12Features features12{};
            features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
            void** next = &features12.pNext;
            if (info.api_version >= VK_API_VERSION_1_3) {
                features12.pNext = &features13;
                next = &features13.pNext;
            }
            if (info.acceleration_structure_extension) { *next = &acceleration; next = &acceleration.pNext; }
            if (info.ray_query_extension) *next = &ray;
            VkPhysicalDeviceFeatures2 features{};
            features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
            features.pNext = &features12;
            vkGetPhysicalDeviceFeatures2(physical, &features);
            info.buffer_device_address = features12.bufferDeviceAddress == VK_TRUE;
            info.synchronization2 = features13.synchronization2 == VK_TRUE;
            info.acceleration_structure = acceleration.accelerationStructure == VK_TRUE;
            info.ray_query = ray.rayQuery == VK_TRUE;
        }
        devices_.push_back(std::move(info));
    }
}

void VulkanContext::create_device() {
    const auto& chosen = devices_[selected_];
    const float priority = 1.0F;
    VkDeviceQueueCreateInfo queue{};
    queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queue.queueFamilyIndex = chosen.compute_queue->family;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;

    // Build a fresh chain: supported features and enabled features are different things.
    VkPhysicalDeviceRayQueryFeaturesKHR ray{};
    ray.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
    ray.rayQuery = VK_TRUE;
    VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration{};
    acceleration.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
    acceleration.pNext = &ray;
    acceleration.accelerationStructure = VK_TRUE;
    VkPhysicalDeviceVulkan13Features features13{};
    features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    features13.pNext = &acceleration;
    features13.synchronization2 = VK_TRUE;
    VkPhysicalDeviceVulkan12Features features12{};
    features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    features12.pNext = &features13;
    features12.bufferDeviceAddress = VK_TRUE;
    VkPhysicalDeviceFeatures core{};
    core.shaderFloat64 = chosen.shader_float64 ? VK_TRUE : VK_FALSE;

    std::vector<const char*> extensions{VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
        VK_KHR_RAY_QUERY_EXTENSION_NAME, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME};
    if (surface_) extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    VkDeviceCreateInfo create{};
    create.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    create.pNext = &features12;
    create.queueCreateInfoCount = 1;
    create.pQueueCreateInfos = &queue;
    create.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
    create.ppEnabledExtensionNames = extensions.data();
    create.pEnabledFeatures = &core;
    check(vkCreateDevice(physical_devices_[selected_], &create, nullptr, &device_), "vkCreateDevice");
    vkGetDeviceQueue(device_, queue.queueFamilyIndex, 0, &queue_);
    if (queue_ == VK_NULL_HANDLE) throw std::runtime_error("The requested Vulkan queue is unavailable.");
}

void VulkanContext::print_report(std::ostream& output) const {
    output << "Vulkan winding-number lab - device report\n"
           << "Loader API: " << api_version_string(loader_version_) << "\nRequested API: 1.3\n"
           << "Validation + synchronization validation: " << (validation_ ? "enabled" : "disabled") << "\n";
    for (std::size_t i = 0; i < devices_.size(); ++i) {
        const auto& device = devices_[i];
        output << "\nGPU [" << i << "]: " << device.name << "\n"
               << "  Device API: " << api_version_string(device.api_version) << '\n'
               << "  Device-local heaps: " << device.device_local_bytes / (1024 * 1024) << " MiB (capacity, not free memory)\n";
        if (!device.driver.empty()) output << "  Driver: " << device.driver << '\n';
        output << "  FP64 support: " << yes_no(device.shader_float64) << '\n';
        const auto reasons = rejection_reasons(device);
        if (!reasons.empty()) {
            for (const auto& reason : reasons) output << "  Rejected: " << reason << '\n';
        } else {
            output << "  Required extensions and features: supported\n"
                   << "  Compute queue family: " << device.compute_queue->family
                   << ", timestamp bits: " << device.compute_queue->timestamp_bits
                   << ", timestamp period: " << device.timestamp_period_ns << " ns\n";
        }
    }
    output << "\nSelected GPU [" << selected_ << "]: " << devices_[selected_].name << '\n'
           << "Enabled: accelerationStructure, rayQuery, bufferDeviceAddress, synchronization2\n"
           << "FP64 enabled: " << yes_no(devices_[selected_].shader_float64) << '\n'
           << "Logical device and compute queue created successfully.\n";
    if (surface_) output << "Window surface and swapchain extension enabled; selected queue supports presentation.\n";
}

void VulkanContext::cleanup() noexcept {
    // Jobs complete their own submissions before releasing resources. This is a
    // final best-effort wait during context teardown, including exception paths.
    if (device_) {
        (void)vkDeviceWaitIdle(device_);
        vkDestroyDevice(device_, nullptr);
        device_ = VK_NULL_HANDLE;
    }
    if (surface_) { vkDestroySurfaceKHR(instance_, surface_, nullptr); surface_ = VK_NULL_HANDLE; }
    if (messenger_) {
        const auto destroy = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(instance_, "vkDestroyDebugUtilsMessengerEXT"));
        if (destroy) destroy(instance_, messenger_, nullptr);
        messenger_ = VK_NULL_HANDLE;
    }
    if (instance_) { vkDestroyInstance(instance_, nullptr); instance_ = VK_NULL_HANDLE; }
}

} // namespace winding
