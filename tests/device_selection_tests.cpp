#include "vulkan/device_selection.hpp"

#include <array>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template <typename Call>
void require_rejection(Call call, const char* message) {
    try { call(); }
    catch (const std::runtime_error&) { return; }
    throw std::runtime_error(message);
}

winding::DeviceInfo capable_gpu() {
    winding::DeviceInfo device;
    device.name = "Capable discrete GPU";
    device.api_version = VK_API_VERSION_1_3;
    device.type = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
    device.compute_queue = winding::ComputeQueueInfo{0, 64};
    device.timestamp_period_ns = 1.0F;
    device.acceleration_structure_extension = true;
    device.ray_query_extension = true;
    device.deferred_host_operations_extension = true;
    device.acceleration_structure = true;
    device.ray_query = true;
    device.buffer_device_address = true;
    device.synchronization2 = true;
    return device;
}
} // namespace

int main() {
    try {
        auto integrated = capable_gpu();
        integrated.name = "Integrated GPU enumerated first";
        integrated.type = VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
        integrated.api_version = VK_API_VERSION_1_2;
        std::array devices{integrated, capable_gpu()};
        require(winding::select_device(devices) == 1, "An unsuitable first GPU must not be selected.");
        require_rejection([&] { winding::select_device(devices, 0); }, "An override must not bypass capability checks.");
        require_rejection([&] { winding::select_device(devices, 2); }, "Out-of-range GPU indices must be rejected.");
        require(winding::rejection_reasons(devices[1]).empty(), "FP64 must remain optional for FP32 methods.");

        devices[0].api_version = VK_API_VERSION_1_3;
        require(winding::select_device(devices) == 1, "Prefer a suitable discrete GPU over a suitable integrated GPU.");
        devices[1].ray_query = false;
        require(winding::select_device(devices) == 0, "A discrete GPU missing a required feature must be skipped.");
        devices[0].compute_queue->timestamp_bits = 0;
        require_rejection([&] { winding::select_device(devices); }, "No suitable device must fail with an error.");
        require_rejection([] { winding::select_device({}); }, "An empty physical-device list must be rejected.");

        auto missing_dependency = capable_gpu();
        missing_dependency.deferred_host_operations_extension = false;
        require(!winding::rejection_reasons(missing_dependency).empty(), "Acceleration-structure extension dependencies must be required.");
        auto window_gpu = capable_gpu();
        window_gpu.requires_presentation = true;
        require(!winding::rejection_reasons(window_gpu).empty(), "Window mode must require presentation support.");
        window_gpu.swapchain_extension = true;
        window_gpu.presentation_queue = true;
        require(winding::rejection_reasons(window_gpu).empty(), "A capable window device must be accepted.");
        std::cout << "Device selection checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
