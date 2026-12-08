#include "visualization/gradient_window.hpp"
#include "visualization/heatmap_window.hpp"
#include "visualization/comparison_view.hpp"
#include "algorithms/ray_query/ray_scene.hpp"
#include "algorithms/brute_force/brute_force.hpp"
#include "vulkan/buffer.hpp"
#include "vulkan/check.hpp"
#include "vulkan/shader.hpp"
#include "vulkan/submission.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <vulkan/vulkan_win32.h>

namespace winding {
namespace {
constexpr auto window_class = L"WindingGradientWindow";

class NativeWindow {
public:
    explicit NativeWindow(bool hidden,bool comparison=false) : geometry_enabled(comparison) {
        (void)SetProcessDPIAware();
        instance = GetModuleHandleW(nullptr);
        WNDCLASSW description{};
        description.lpfnWndProc = procedure;
        description.hInstance = instance;
        description.lpszClassName = window_class;
        description.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        if (!RegisterClassW(&description)) throw std::runtime_error("Cannot register the gradient window class.");
        RECT rectangle{0, 0, comparison ? 1280L : 960L, comparison ? 800L : 540L};
        AdjustWindowRect(&rectangle, WS_OVERLAPPEDWINDOW, FALSE);
        handle = CreateWindowExW(0, window_class, L"Vulkan compute gradient - Escape to close", WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, rectangle.right - rectangle.left, rectangle.bottom - rectangle.top,
            nullptr, nullptr, instance, this);
        if (!handle) { UnregisterClassW(window_class, instance); throw std::runtime_error("Cannot create the gradient window."); }
        if (!hidden) ShowWindow(handle, SW_SHOW);
    }
    ~NativeWindow() { if (handle) DestroyWindow(handle); UnregisterClassW(window_class, instance); }
    NativeWindow(const NativeWindow&) = delete;
    NativeWindow& operator=(const NativeWindow&) = delete;
    void poll() {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) closed = true;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    VkExtent2D extent() const {
        if (IsIconic(handle)) return {};
        RECT client{};
        if (!GetClientRect(handle, &client)) throw std::runtime_error("Cannot query window dimensions.");
        return {static_cast<std::uint32_t>(client.right), static_cast<std::uint32_t>(client.bottom)};
    }
    void resize(int width, int height) {
        RECT rectangle{0, 0, width, height};
        AdjustWindowRect(&rectangle, WS_OVERLAPPEDWINDOW, FALSE);
        if (!SetWindowPos(handle, nullptr, 0, 0, rectangle.right - rectangle.left, rectangle.bottom - rectangle.top,
                          SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE)) throw std::runtime_error("Cannot resize test window.");
    }
    void set_offset(double value) {
        value = std::clamp(value, slider_minimum, slider_maximum);
        if (value != requested_offset) { requested_offset = value; ++revision; }
    }
    void mouse_offset(int x) {
        const auto geometry = slider_geometry(extent());
        const double fraction = std::clamp((double(x)-geometry.x)/std::max(1U, geometry.width-1), 0.0, 1.0);
        set_offset(slider_minimum + fraction*(slider_maximum-slider_minimum));
    }
    std::uint32_t slider_position() const {
        return static_cast<std::uint32_t>(std::lround(65535.0*(requested_offset-slider_minimum)/(slider_maximum-slider_minimum)));
    }
    bool slider_enabled = false, dragging = false;
    bool geometry_enabled=false,orbiting=false;
    int orbit_x=0,orbit_y=0;
    OrbitCamera camera;
    std::uint32_t camera_revision=0;
    double slider_minimum = 0, slider_maximum = 0, requested_offset = 0;
    std::uint64_t revision = 0;
    HWND handle = nullptr;
    HINSTANCE instance = nullptr;
    bool closed = false;
    bool resized = true;
private:
    static LRESULT CALLBACK procedure(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
        auto* self = reinterpret_cast<NativeWindow*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
        if (message == WM_NCCREATE) {
            self = static_cast<NativeWindow*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
            SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        if (self) {
            if (message == WM_CLOSE || (message == WM_KEYDOWN && wparam == VK_ESCAPE)) { self->closed = true; return 0; }
            if (message == WM_SIZE) self->resized = true;
            if (self->slider_enabled) {
                const int x = static_cast<short>(LOWORD(lparam)), y = static_cast<short>(HIWORD(lparam));
                if (message == WM_LBUTTONDOWN) {
                    const auto geometry = slider_geometry(self->extent());
                    if (x >= int(geometry.x)-8 && x <= int(geometry.x+geometry.width)+8 && std::abs(y-int(geometry.y)) <= 16) {
                        self->dragging = true; SetCapture(handle); self->mouse_offset(x); return 0;
                    }
                    const auto size=self->extent();
                    if (self->geometry_enabled && size.width && size.height && comparison_layout(size.width,size.height,{1,1}).mesh.contains(x,y)) {
                        self->orbiting=true; self->orbit_x=x; self->orbit_y=y; SetCapture(handle); return 0;
                    }
                }
                if (message==WM_MOUSEMOVE && self->orbiting) {
                    if (x!=self->orbit_x || y!=self->orbit_y) {
                        self->camera.orbit(x-self->orbit_x,y-self->orbit_y); ++self->camera_revision;
                        self->orbit_x=x; self->orbit_y=y;
                    }
                    return 0;
                }
                if (message==WM_LBUTTONUP && self->orbiting) { self->orbiting=false; ReleaseCapture(); return 0; }
                if (message==WM_MOUSEWHEEL && self->geometry_enabled) {
                    POINT point{x,y}; ScreenToClient(handle,&point);
                    const auto size=self->extent();
                    if (size.width && size.height && comparison_layout(size.width,size.height,{1,1}).mesh.contains(point.x,point.y)) {
                        self->camera.zoom(double(static_cast<short>(HIWORD(wparam)))/120); ++self->camera_revision; return 0;
                    }
                }
                if (message == WM_MOUSEMOVE && self->dragging) { self->mouse_offset(x); return 0; }
                if (message == WM_LBUTTONUP && self->dragging) { self->mouse_offset(x); self->dragging = false; ReleaseCapture(); return 0; }
                if (message == WM_CAPTURECHANGED) { self->dragging = false; self->orbiting=false; }
                if (message == WM_KEYDOWN) {
                    if (wparam=='C' && self->geometry_enabled) { self->camera=OrbitCamera{}; ++self->camera_revision; return 0; }
                    const double step = (self->slider_maximum-self->slider_minimum)/200;
                    if (wparam == VK_LEFT || wparam == VK_DOWN) { self->set_offset(self->requested_offset-step); return 0; }
                    if (wparam == VK_RIGHT || wparam == VK_UP) { self->set_offset(self->requested_offset+step); return 0; }
                    if (wparam == 'R' || wparam == VK_HOME) { self->set_offset(0); return 0; }
                }
            }
            if (message == WM_TIMER && wparam == 1) { KillTimer(handle, 1); ShowWindow(handle, SW_RESTORE); return 0; }
        }
        if (message == WM_ERASEBKGND) return 1;
        if (message == WM_PAINT) { PAINTSTRUCT paint{}; BeginPaint(handle, &paint); EndPaint(handle, &paint); return 0; }
        return DefWindowProcW(handle, message, wparam, lparam);
    }
};

class GradientImage {
public:
    GradientImage(const VulkanContext& context, VkExtent2D extent) : device(context.device()),tracker(context.memory()) {
        try {
            VkImageCreateInfo create{};
            create.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            create.imageType = VK_IMAGE_TYPE_2D;
            create.format = VK_FORMAT_R8G8B8A8_UNORM;
            create.extent = {extent.width, extent.height, 1};
            create.mipLevels = 1; create.arrayLayers = 1;
            create.samples = VK_SAMPLE_COUNT_1_BIT;
            create.tiling = VK_IMAGE_TILING_OPTIMAL;
            create.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
            create.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
            check_result(vkCreateImage(device, &create, nullptr, &image), "vkCreateImage");
            VkMemoryRequirements requirements{};
            vkGetImageMemoryRequirements(device, image, &requirements);
            VkPhysicalDeviceMemoryProperties properties{};
            vkGetPhysicalDeviceMemoryProperties(context.physical_device(), &properties);
            std::optional<std::uint32_t> type;
            for (std::uint32_t i = 0; i < properties.memoryTypeCount; ++i) {
                if ((requirements.memoryTypeBits & (1U << i)) && (properties.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) {
                    type = i; break;
                }
            }
            if (!type) throw std::runtime_error("No device-local storage image memory.");
            VkMemoryAllocateInfo allocation{};
            allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocation.allocationSize = requirements.size; allocation.memoryTypeIndex = *type;
            check_result(vkAllocateMemory(device, &allocation, nullptr, &memory), "vkAllocateMemory(image)");
            allocated=requirements.size; tracker.allocate(allocated,true,MemoryKind::display);
            check_result(vkBindImageMemory(device, image, memory, 0), "vkBindImageMemory");
            VkImageViewCreateInfo image_view{};
            image_view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            image_view.image = image; image_view.viewType = VK_IMAGE_VIEW_TYPE_2D;
            image_view.format = create.format;
            image_view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            check_result(vkCreateImageView(device, &image_view, nullptr, &view), "vkCreateImageView");
        } catch (...) { cleanup(); throw; }
    }
    ~GradientImage() { cleanup(); }
    GradientImage(const GradientImage&) = delete;
    GradientImage& operator=(const GradientImage&) = delete;
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
private:
    void cleanup() noexcept {
        if (view) vkDestroyImageView(device, view, nullptr);
        if (image) vkDestroyImage(device, image, nullptr);
        if (memory) { vkFreeMemory(device, memory, nullptr); tracker.release(allocated,true,MemoryKind::display); memory=VK_NULL_HANDLE; }
    }
    VkDevice device;
    MemoryTracker& tracker;
    VkDeviceSize allocated=0;
    VkDeviceMemory memory = VK_NULL_HANDLE;
};

void image_barrier(VkCommandBuffer command, VkImage image, VkImageLayout old_layout, VkImageLayout new_layout,
                    VkPipelineStageFlags2 source_stage, VkAccessFlags2 source_access,
                    VkPipelineStageFlags2 destination_stage, VkAccessFlags2 destination_access) {
    VkImageMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barrier.oldLayout = old_layout; barrier.newLayout = new_layout;
    barrier.srcStageMask = source_stage; barrier.srcAccessMask = source_access;
    barrier.dstStageMask = destination_stage; barrier.dstAccessMask = destination_access;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image; barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.imageMemoryBarrierCount = 1; dependency.pImageMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(command, &dependency);
}

class ComputeImageRenderer {
public:
    ComputeImageRenderer(const VulkanContext& context, const std::filesystem::path& shader, bool verify, HeatmapData* heatmap = nullptr)
        : context(context), device(context.device()), verify(verify), heatmap(heatmap) {
        try { initialize(shader); } catch (...) { cleanup(); throw; }
    }
    ~ComputeImageRenderer() { cleanup(); }
    ComputeImageRenderer(const ComputeImageRenderer&) = delete;
    ComputeImageRenderer& operator=(const ComputeImageRenderer&) = delete;

    void set_slider(std::uint32_t position) {
        heatmap->slider_position = position;
        parameters.slider_position = position;
    }
    void set_camera(const OrbitCamera& next) { camera=next; }
    void replace_field(HeatmapData next) {
        validate_heatmap(next);
        if (next.resolution != heatmap->resolution || next.physical_extent != heatmap->physical_extent ||
            next.comparison != heatmap->comparison || next.primary_fp64 != heatmap->primary_fp64 || next.paper_base!=heatmap->paper_base || next.paper_robust!=heatmap->paper_robust || next.ray_retry!=heatmap->ray_retry ||
            next.geometry!=heatmap->geometry || next.methods!=heatmap->methods || next.error_max!=heatmap->error_max) {
            throw std::runtime_error("Interactive heatmap geometry or precision changed unexpectedly.");
        }
        // The previous frame must finish reading this host-visible field before
        // we overwrite it. Presentation subsequently reads the rendered image.
        check_result(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX), "vkWaitForFences(field update)");
        field->write_bytes(std::as_bytes(std::span(next.values)));
        next.slider = heatmap->slider; next.slider_position = heatmap->slider_position;
        *heatmap = std::move(next);
        parameters=heatmap_parameters(*heatmap,extent);
    }

    void recreate(VkExtent2D requested) {
        check_result(vkDeviceWaitIdle(device), "vkDeviceWaitIdle(resize)");
        clear_swapchain();
        VkSurfaceCapabilitiesKHR capabilities{};
        check_result(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(context.physical_device(), context.surface(), &capabilities), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        if (!(capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT)) throw std::runtime_error("Window swapchain cannot receive image transfers.");
        extent = capabilities.currentExtent;
        if (extent.width == std::numeric_limits<std::uint32_t>::max()) {
            extent.width = std::clamp(requested.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
            extent.height = std::clamp(requested.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
        }
        if (extent.width == 0 || extent.height == 0) return;
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(context.physical_device(), &properties);
        if (properties.limits.maxComputeWorkGroupInvocations < 256 || properties.limits.maxComputeWorkGroupSize[0] < 16 ||
            properties.limits.maxComputeWorkGroupSize[1] < 16 || (extent.width + 15) / 16 > properties.limits.maxComputeWorkGroupCount[0] ||
            (extent.height + 15) / 16 > properties.limits.maxComputeWorkGroupCount[1]) throw std::runtime_error("Gradient dispatch exceeds device limits.");
        std::uint32_t count = 0;
        check_result(vkGetPhysicalDeviceSurfaceFormatsKHR(context.physical_device(), context.surface(), &count, nullptr), "surface formats");
        std::vector<VkSurfaceFormatKHR> formats(count);
        check_result(vkGetPhysicalDeviceSurfaceFormatsKHR(context.physical_device(), context.surface(), &count, formats.data()), "surface formats");
        std::optional<VkSurfaceFormatKHR> chosen;
        for (const auto& format : formats) {
            if ((format.format == VK_FORMAT_B8G8R8A8_UNORM || format.format == VK_FORMAT_R8G8B8A8_UNORM || format.format == VK_FORMAT_UNDEFINED) &&
                format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                chosen = format; if (chosen->format == VK_FORMAT_UNDEFINED) chosen->format = VK_FORMAT_B8G8R8A8_UNORM;
                break;
            }
        }
        if (!chosen) throw std::runtime_error("Gradient requires an RGBA8/BGRA8 UNORM surface format.");
        VkFormatProperties source{}, destination{};
        vkGetPhysicalDeviceFormatProperties(context.physical_device(), VK_FORMAT_R8G8B8A8_UNORM, &source);
        vkGetPhysicalDeviceFormatProperties(context.physical_device(), chosen->format, &destination);
        if (!(source.optimalTilingFeatures & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT) ||
            !(source.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_SRC_BIT) ||
            !(destination.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT)) throw std::runtime_error("Required image storage/blit formats are unsupported.");
        auto image_count = capabilities.minImageCount + 1;
        if (capabilities.maxImageCount && image_count > capabilities.maxImageCount) image_count = capabilities.maxImageCount;
        VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        for (const auto candidate : {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
                                     VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR}) {
            if (capabilities.supportedCompositeAlpha & candidate) { alpha = candidate; break; }
        }
        VkSwapchainCreateInfoKHR create{};
        create.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        create.surface = context.surface(); create.minImageCount = image_count;
        create.imageFormat = chosen->format; create.imageColorSpace = chosen->colorSpace;
        create.imageExtent = extent; create.imageArrayLayers = 1; create.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        create.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE; create.preTransform = capabilities.currentTransform;
        create.compositeAlpha = alpha; create.presentMode = VK_PRESENT_MODE_FIFO_KHR; create.clipped = VK_TRUE;
        check_result(vkCreateSwapchainKHR(device, &create, nullptr, &swapchain), "vkCreateSwapchainKHR");
        check_result(vkGetSwapchainImagesKHR(device, swapchain, &count, nullptr), "vkGetSwapchainImagesKHR");
        images.resize(count);
        check_result(vkGetSwapchainImagesKHR(device, swapchain, &count, images.data()), "vkGetSwapchainImagesKHR");
        VkSemaphoreCreateInfo semaphore{}; semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        finished.resize(count, VK_NULL_HANDLE);
        for (auto& value : finished) check_result(vkCreateSemaphore(device, &semaphore, nullptr, &value), "vkCreateSemaphore(present)");
        gradient = std::make_unique<GradientImage>(context, extent);
        if (heatmap) parameters = heatmap_parameters(*heatmap, extent);
        if (verify) readback = std::make_unique<Buffer>(context, VkDeviceSize{extent.width} * extent.height * 4,
            VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT,MemoryKind::display);
        const VkDescriptorImageInfo image_info{VK_NULL_HANDLE, gradient->view, VK_IMAGE_LAYOUT_GENERAL};
        VkWriteDescriptorSet write{};
        write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; write.dstSet = descriptor;
        write.descriptorCount = 1; write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE; write.pImageInfo = &image_info;
        vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        initialized = false;
        ++recreations;
        std::cout << (heatmap ? "Heatmap" : "Gradient") << " surface: " << extent.width << " x " << extent.height << ", " << images.size() << " swapchain images\n";
    }

    bool draw() {
        const auto frame_start=std::chrono::steady_clock::now();
        if (!swapchain) return false;
        check_result(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX), "vkWaitForFences(frame)");
        read_frame_times();
        if (research()) {
            const auto view=comparison_parameters(*heatmap->geometry,camera,extent.width,extent.height,
                heatmap->methods,heatmap->error_max,heatmap->displayed_offset);
            view_data->write_bytes(std::as_bytes(std::span(&view,1)));
        }
        std::uint32_t index = 0;
        const auto acquired = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, available, VK_NULL_HANDLE, &index);
        if (acquired == VK_ERROR_OUT_OF_DATE_KHR) return false;
        if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR) check_result(acquired, "vkAcquireNextImageKHR");
        check_result(vkResetCommandPool(device, command_pool, 0), "vkResetCommandPool");
        VkCommandBufferBeginInfo begin{}; begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check_result(vkBeginCommandBuffer(command, &begin), "vkBeginCommandBuffer(frame)");
        vkCmdResetQueryPool(command,frame_queries,0,4);
        timestamp_boundary(command,frame_queries,0);
        if (research() && !scene_visible) {
            memory_barrier(command,VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR|VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR|VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR|VK_ACCESS_2_SHADER_READ_BIT);
        }
        image_barrier(command, gradient->image, initialized ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_GENERAL, initialized ? VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT : VK_PIPELINE_STAGE_2_NONE,
            initialized ? VK_ACCESS_2_TRANSFER_READ_BIT : VK_ACCESS_2_NONE,
            VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT);
        vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, 0, 1, &descriptor, 0, nullptr);
        if (heatmap) vkCmdPushConstants(command, pipeline_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(parameters), &parameters);
        timestamp_boundary(command,frame_queries,1);
        vkCmdDispatch(command, (extent.width + 15) / 16, (extent.height + 15) / 16, 1);
        timestamp_boundary(command,frame_queries,2);
        image_barrier(command, gradient->image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT,
            VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        if (verify) {
            VkBufferImageCopy copy{}; copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            copy.imageExtent = {extent.width, extent.height, 1};
            vkCmdCopyImageToBuffer(command, gradient->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback->handle(), 1, &copy);
            VkMemoryBarrier2 barrier{}; barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
            barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT; barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            barrier.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT; barrier.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;
            VkDependencyInfo dependency{}; dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
            dependency.memoryBarrierCount = 1; dependency.pMemoryBarriers = &barrier;
            vkCmdPipelineBarrier2(command, &dependency);
        }
        image_barrier(command, images[index], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            // Match the acquire semaphore wait stage: discarding old contents
            // does not permit transitioning an image still owned by presentation.
            VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_NONE,
            VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        VkImageBlit blit{};
        blit.srcSubresource = blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        blit.srcOffsets[1] = blit.dstOffsets[1] = {static_cast<std::int32_t>(extent.width), static_cast<std::int32_t>(extent.height), 1};
        vkCmdBlitImage(command, gradient->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, images[index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1, &blit, VK_FILTER_NEAREST);
        image_barrier(command, images[index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_NONE);
        timestamp_boundary(command,frame_queries,3);
        check_result(vkEndCommandBuffer(command), "vkEndCommandBuffer(frame)");
        VkSemaphoreSubmitInfo wait{}; wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        wait.semaphore = available; wait.stageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        VkSemaphoreSubmitInfo signal{}; signal.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
        signal.semaphore = finished[index]; signal.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        VkCommandBufferSubmitInfo commands{}; commands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO; commands.commandBuffer = command;
        VkSubmitInfo2 submit{}; submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submit.waitSemaphoreInfoCount = 1; submit.pWaitSemaphoreInfos = &wait;
        submit.commandBufferInfoCount = 1; submit.pCommandBufferInfos = &commands;
        submit.signalSemaphoreInfoCount = 1; submit.pSignalSemaphoreInfos = &signal;
        check_result(vkResetFences(device, 1, &fence), "vkResetFences");
        check_result(vkQueueSubmit2(context.compute_queue(), 1, &submit, fence), "vkQueueSubmit2(frame)");
        ++submitted_frames;
        frame_stamped=true;
        if (research()) scene_visible=true;
        initialized = true;
        VkPresentInfoKHR present{}; present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present.waitSemaphoreCount = 1; present.pWaitSemaphores = &finished[index];
        present.swapchainCount = 1; present.pSwapchains = &swapchain; present.pImageIndices = &index;
        const auto result = vkQueuePresentKHR(context.compute_queue(), &present);
        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR && result != VK_ERROR_OUT_OF_DATE_KHR) check_result(result, "vkQueuePresentKHR");
        if (verify) verify_pixels();
        frame_wall_ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-frame_start).count();
        return result == VK_SUCCESS && acquired == VK_SUCCESS;
    }

    void capture(const std::filesystem::path& path) const {
        if (last_pixels.empty()) throw std::runtime_error("No computed image is available to capture.");
        if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary);
        output << "P6\n" << last_extent.width << ' ' << last_extent.height << "\n255\n";
        for (std::size_t i = 0; i < last_pixels.size(); i += 4) output.write(reinterpret_cast<const char*>(last_pixels.data() + i), 3);
        if (!output) throw std::runtime_error("Cannot write PPM capture: " + path.string());
    }
    std::uint32_t recreations = 0;
    std::uint32_t verified_frames = 0;
    std::uint32_t readback_frames = 0;
    std::uint32_t submitted_frames = 0;
    std::uint32_t timed_frames=0;
    double display_ms=0,frame_ms=0,frame_wall_ms=0;
    void finish_timing() {
        if (frame_stamped) { check_result(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_MAX),"vkWaitForFences(profile)"); read_frame_times(); }
    }
    VkDeviceSize swapchain_estimate() const { return VkDeviceSize(extent.width)*extent.height*4*images.size(); }
    VkExtent2D current_extent() const { return extent; }
private:
    void read_frame_times() {
        if (!frame_stamped) return;
        std::uint64_t ticks[4]{};
        check_result(vkGetQueryPoolResults(device,frame_queries,0,4,sizeof(ticks),ticks,sizeof(ticks[0]),VK_QUERY_RESULT_64_BIT),"vkGetQueryPoolResults(frame)");
        const auto bits=context.device_info().compute_queue->timestamp_bits;
        const auto mask=bits==64 ? ~std::uint64_t{0} : (std::uint64_t{1}<<bits)-1;
        const auto scale=context.device_info().timestamp_period_ns*1e-6;
        display_ms+=double((ticks[2]-ticks[1])&mask)*scale; frame_ms+=double((ticks[3]-ticks[0])&mask)*scale;
        ++timed_frames; frame_stamped=false;
    }
    bool research() const { return heatmap && bool(heatmap->geometry); }
    void initialize(const std::filesystem::path& path) {
        const auto words = read_spirv(path);
        VkShaderModuleCreateInfo module{}; module.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        module.codeSize = words.size() * 4; module.pCode = words.data();
        check_result(vkCreateShaderModule(device, &module, nullptr, &shader), "vkCreateShaderModule(gradient)");
        const std::array<VkDescriptorSetLayoutBinding, 6> bindings{{
            {0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
            {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
            {2, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
            {3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
            {4, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
            {5, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}}};
        VkDescriptorSetLayoutCreateInfo layout{}; layout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layout.bindingCount = research() ? 6U : heatmap ? 2U : 1U; layout.pBindings = bindings.data();
        check_result(vkCreateDescriptorSetLayout(device, &layout, nullptr, &descriptor_layout), "vkCreateDescriptorSetLayout(gradient)");
        const std::array<VkDescriptorPoolSize, 3> sizes{{{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1},
            {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, research() ? 4U : 1U},{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1}}};
        VkDescriptorPoolCreateInfo pool{}; pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pool.maxSets = 1; pool.poolSizeCount = research() ? 3U : heatmap ? 2U : 1U; pool.pPoolSizes = sizes.data();
        check_result(vkCreateDescriptorPool(device, &pool, nullptr, &descriptor_pool), "vkCreateDescriptorPool(gradient)");
        VkDescriptorSetAllocateInfo set{}; set.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        set.descriptorPool = descriptor_pool; set.descriptorSetCount = 1; set.pSetLayouts = &descriptor_layout;
        check_result(vkAllocateDescriptorSets(device, &set, &descriptor), "vkAllocateDescriptorSets(gradient)");
        if (heatmap) {
            validate_heatmap(*heatmap);
            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(context.physical_device(), &properties);
            const VkDeviceSize bytes = heatmap->values.size() * sizeof(float);
            if (bytes > properties.limits.maxStorageBufferRange) throw std::runtime_error("Heatmap field exceeds the storage-buffer limit.");
            field = std::make_unique<Buffer>(context, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,MemoryKind::display);
            field->write_bytes(std::as_bytes(std::span(heatmap->values)));
            const VkDescriptorBufferInfo info{field->handle(), 0, bytes};
            VkWriteDescriptorSet write{}; write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet = descriptor; write.dstBinding = 1; write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; write.pBufferInfo = &info;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
        if (research()) {
            view_scene=std::make_unique<RayScene>(context,heatmap->geometry->mesh,MemoryKind::display);
            view_data=std::make_unique<Buffer>(context,sizeof(ComparisonParameters),VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,MemoryKind::display);
            const auto tlas=view_scene->tlas();
            VkWriteDescriptorSetAccelerationStructureKHR acceleration{};
            acceleration.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR;
            acceleration.accelerationStructureCount=1; acceleration.pAccelerationStructures=&tlas;
            const VkDescriptorBufferInfo infos[]{view_scene->vertex_data(),view_scene->index_data(),{view_data->handle(),0,sizeof(ComparisonParameters)}};
            std::array<VkWriteDescriptorSet,4> writes{};
            for (std::uint32_t i=0;i<4;++i) {
                auto& w=writes[i]; w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w.dstSet=descriptor; w.dstBinding=i+2; w.descriptorCount=1;
                w.descriptorType=i==0 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                if (i==0) w.pNext=&acceleration; else w.pBufferInfo=&infos[i-1];
            }
            vkUpdateDescriptorSets(device,4,writes.data(),0,nullptr);
        }
        const VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(HeatmapParameters)};
        VkPipelineLayoutCreateInfo pipeline_info{}; pipeline_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_info.setLayoutCount = 1; pipeline_info.pSetLayouts = &descriptor_layout;
        if (heatmap) { pipeline_info.pushConstantRangeCount = 1; pipeline_info.pPushConstantRanges = &push; }
        check_result(vkCreatePipelineLayout(device, &pipeline_info, nullptr, &pipeline_layout), "vkCreatePipelineLayout(gradient)");
        VkComputePipelineCreateInfo pipeline_create{}; pipeline_create.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        pipeline_create.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        pipeline_create.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; pipeline_create.stage.module = shader; pipeline_create.stage.pName = "main";
        pipeline_create.layout = pipeline_layout;
        check_result(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipeline_create, nullptr, &pipeline), "vkCreateComputePipelines(gradient)");
        VkCommandPoolCreateInfo commands{}; commands.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        commands.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; commands.queueFamilyIndex = context.device_info().compute_queue->family;
        check_result(vkCreateCommandPool(device, &commands, nullptr, &command_pool), "vkCreateCommandPool(window)");
        VkCommandBufferAllocateInfo allocate{}; allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocate.commandPool = command_pool; allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; allocate.commandBufferCount = 1;
        check_result(vkAllocateCommandBuffers(device, &allocate, &command), "vkAllocateCommandBuffers(window)");
        VkFenceCreateInfo frame_fence{}; frame_fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO; frame_fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        check_result(vkCreateFence(device, &frame_fence, nullptr, &fence), "vkCreateFence(window)");
        VkSemaphoreCreateInfo semaphore{}; semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        check_result(vkCreateSemaphore(device, &semaphore, nullptr, &available), "vkCreateSemaphore(acquire)");
        VkQueryPoolCreateInfo queries{}; queries.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        queries.queryType=VK_QUERY_TYPE_TIMESTAMP; queries.queryCount=4;
        check_result(vkCreateQueryPool(device,&queries,nullptr,&frame_queries),"vkCreateQueryPool(frame)");
    }
    void verify_pixels() {
        check_result(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX), "vkWaitForFences(readback)");
        last_pixels.resize(static_cast<std::size_t>(extent.width) * extent.height * 4);
        std::memcpy(last_pixels.data(), readback->map_for_read(), last_pixels.size());
        if (!heatmap) for (std::uint32_t y = 0; y < extent.height; ++y) for (std::uint32_t x = 0; x < extent.width; ++x) {
            const auto i = (std::size_t{y} * extent.width + x) * 4;
            const auto r = static_cast<int>(std::lround(255.0 * x / std::max(1U, extent.width - 1)));
            const auto g = static_cast<int>(std::lround(255.0 * y / std::max(1U, extent.height - 1)));
            if (std::abs(int(last_pixels[i]) - r) > 1 || std::abs(int(last_pixels[i + 1]) - g) > 1 ||
                std::abs(int(last_pixels[i + 2]) - 64) > 1 || last_pixels[i + 3] != 255) throw std::runtime_error("Gradient pixel verification failed.");
        }
        last_extent = extent; ++readback_frames;
        if (!heatmap) ++verified_frames;
    }
    void clear_swapchain() noexcept {
        readback.reset(); gradient.reset();
        for (const auto semaphore : finished) if (semaphore) vkDestroySemaphore(device, semaphore, nullptr);
        finished.clear(); images.clear();
        if (swapchain) { vkDestroySwapchainKHR(device, swapchain, nullptr); swapchain = VK_NULL_HANDLE; }
    }
    void cleanup() noexcept {
        (void)vkDeviceWaitIdle(device);
        clear_swapchain();
        if (available) vkDestroySemaphore(device, available, nullptr);
        if (frame_queries) vkDestroyQueryPool(device,frame_queries,nullptr);
        if (fence) vkDestroyFence(device, fence, nullptr);
        if (command_pool) vkDestroyCommandPool(device, command_pool, nullptr);
        if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
        if (pipeline_layout) vkDestroyPipelineLayout(device, pipeline_layout, nullptr);
        if (descriptor_pool) vkDestroyDescriptorPool(device, descriptor_pool, nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(device, descriptor_layout, nullptr);
        if (shader) vkDestroyShaderModule(device, shader, nullptr);
        field.reset();
        view_data.reset(); view_scene.reset();
    }
    const VulkanContext& context;
    VkDevice device;
    bool verify;
    HeatmapData* heatmap;
    HeatmapParameters parameters{};
    std::unique_ptr<Buffer> field;
    std::unique_ptr<Buffer> view_data;
    std::unique_ptr<RayScene> view_scene;
    OrbitCamera camera;
    bool scene_visible=false;
    VkExtent2D extent{}, last_extent{};
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    std::vector<VkImage> images;
    std::vector<VkSemaphore> finished;
    std::unique_ptr<GradientImage> gradient;
    std::unique_ptr<Buffer> readback;
    std::vector<std::uint8_t> last_pixels;
    bool initialized = false;
    VkShaderModule shader = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptor_layout = VK_NULL_HANDLE;
    VkDescriptorPool descriptor_pool = VK_NULL_HANDLE;
    VkDescriptorSet descriptor = VK_NULL_HANDLE;
    VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkCommandPool command_pool = VK_NULL_HANDLE;
    VkCommandBuffer command = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkSemaphore available = VK_NULL_HANDLE;
    VkQueryPool frame_queries=VK_NULL_HANDLE;
    bool frame_stamped=false;
};
InteractiveHeatmapResult run_window(ContextOptions options, ValidationMessages& messages,
                 const std::filesystem::path& shader_path, const GradientOptions& settings,
                 const std::function<HeatmapData(const VulkanContext&)>& prepare = {}, const InteractiveHeatmap* live = nullptr) {
    const auto window_start=std::chrono::steady_clock::now();
    // A batch calculation can take time. Show the window once its field is ready.
    NativeWindow window(prepare ? true : settings.hidden,live && bool(live->initial.geometry));
    options.instance_extensions = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
    options.create_surface = [&window](VkInstance instance) {
        VkWin32SurfaceCreateInfoKHR create{}; create.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
        create.hinstance = window.instance; create.hwnd = window.handle;
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        const auto make_surface = reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(vkGetInstanceProcAddr(instance, "vkCreateWin32SurfaceKHR"));
        if (!make_surface) throw std::runtime_error("vkCreateWin32SurfaceKHR is unavailable.");
        check_result(make_surface(instance, &create, nullptr, &surface), "vkCreateWin32SurfaceKHR");
        return surface;
    };
    VulkanContext context(options, messages);
    context.print_report(std::cout);
    std::optional<HeatmapData> heatmap;
    if (live) {
        heatmap = live->initial;
        heatmap->ready=false;
        heatmap->slider = true;
        window.slider_enabled = true;
        window.slider_minimum = live->minimum; window.slider_maximum = live->maximum;
        heatmap->slider_position = window.slider_position();
        validate_heatmap(*heatmap);
        std::cout << "\nLive FP32 slice: offsets [" << live->minimum << ", " << live->maximum << "] world units."
                  << "\nDrag the bottom slider, use arrow keys, or press R/Home to reset. Escape closes."
                  << "\nPurple = 0; yellow = 1; magenta = non-finite. Previous results stay visible while updating."
                  << "\nThis preview recomputes winding values; the full-resolution frame-time target remains unverified.\n";
    }
    if (prepare) {
        heatmap = prepare(context);
        validate_heatmap(*heatmap);
        const auto caption = heatmap->ray_retry ? (heatmap->comparison ? L"Ray retry | FP64 brute force - Escape to close" : L"Ray retry - Escape to close") :
                             heatmap->paper_robust ? (heatmap->comparison ? L"Paper robust | FP64 brute force - Escape to close" : L"Paper robust - Escape to close") :
                             heatmap->paper_base ? (heatmap->comparison ? L"Paper base (uncorrected) | FP64 brute force - Escape to close" : L"Paper base (uncorrected) - Escape to close") :
                             heatmap->comparison ? L"Winding heatmap - FP32 | FP64 - Escape to close" :
                             heatmap->primary_fp64 ? L"Winding heatmap - FP64 - Escape to close" :
                                                    L"Winding heatmap - FP32 - Escape to close";
        if (!SetWindowTextW(window.handle, caption)) throw std::runtime_error("Cannot set heatmap window title.");
        std::cout << "\nHeatmap: " << heatmap->resolution[0] << " x " << heatmap->resolution[1] << " samples per panel"
                  << "\nFixed scale: purple = 0, teal = 0.5, yellow = 1; display clips finite values to [0,1]."
                  << "\nMagenta = non-finite. Slice +u points right; +v points up."
                  << "\nWinding evaluation is complete. Window frames present the computed field; they are not winding frame timings.\n";
        if (!settings.hidden) ShowWindow(window.handle, SW_SHOW);
    }
    ComputeImageRenderer renderer(context, shader_path, settings.verify || settings.capture.has_value(), heatmap ? &*heatmap : nullptr);
    InteractiveHeatmapResult statistics;
    std::uint32_t frames = 0;
    std::uint64_t displayed_revision = UINT64_MAX;
    unsigned exercise_stage = 0;
    auto last_render = std::chrono::steady_clock::now();
    std::wstring previous_caption;
    const auto caption = [&](bool calculating) {
        std::wostringstream text;
        if (heatmap->geometry) {
            const wchar_t* names[]{L"BRUTE",L"ROBUST",L"RETRY",L"BASE"};
            text<<names[heatmap->methods[0]]<<L" vs "<<names[heatmap->methods[1]]<<L" | ABS DIFF [0, "<<heatmap->error_max<<L"] | requested ";
        } else text<<(heatmap->ray_retry ? L"Live ray_retry - requested " : heatmap->paper_robust ? L"Live paper_robust - requested " : heatmap->paper_base ? L"Live paper_base (uncorrected) - requested " : L"Live winding - requested ");
        text<<std::setprecision(6)<<window.requested_offset;
        if (statistics.completed) text << L" | displayed " << statistics.displayed_offset;
        text << (!statistics.completed ? L" | loading first slice" : calculating ? L" | calculating" : L" | ready") << L" | arrows / R / Escape";
        if (heatmap->geometry) text<<L" | drag MESH / wheel / C";
        const auto next = text.str();
        if (next != previous_caption) {
            if (!SetWindowTextW(window.handle, next.c_str())) throw std::runtime_error("Cannot update slice caption.");
            previous_caption = next;
        }
    };
    const auto present = [&] {
        const auto size = window.extent();
        if (size.width == 0 || size.height == 0) return;
        if (window.resized) { renderer.recreate(size); window.resized = false; }
        if (live) renderer.set_slider(window.slider_position());
        if (window.geometry_enabled) renderer.set_camera(window.camera);
        if (!renderer.draw()) window.resized = true;
        if (frames == renderer.submitted_frames) return;
        frames = renderer.submitted_frames;
        last_render = std::chrono::steady_clock::now();
        if (settings.resize_test && frames == 2) window.resize(713, 397);
        if (settings.resize_test && frames == 5) window.resize(1120, 630);
        if (settings.resize_test && !settings.hidden && frames == 7) {
            ShowWindow(window.handle, SW_MINIMIZE);
            if (!SetTimer(window.handle, 1, 100, nullptr)) throw std::runtime_error("Cannot schedule window restore.");
        }
    };
    if (live) {
        caption(true); present();
        if (live->prepare_resources) heatmap->resource_owner=live->prepare_resources(context);
    }
    while (!window.closed) {
        window.poll();
        if (window.closed) break;
        const bool pending = live && displayed_revision != window.revision;
        const bool exercise_pending = live && live->exercise_slider && exercise_stage < 2;
        if (settings.frames && frames >= settings.frames && !pending && !exercise_pending) break;
        if (pending) {
            const auto update_start=std::chrono::steady_clock::now();
            const auto revision = window.revision;
            const double offset = window.requested_offset;
            unsigned pumps = 0;
            const std::function<bool()> pump = [&] {
                window.poll();
                // The integration exercise moves the slider again while a
                // previous request is being evaluated, testing stale rejection.
                if (live->exercise_slider && exercise_stage == 1 && ++pumps >= 2) {
                    const auto geometry = slider_geometry(window.extent());
                    const auto mouse = MAKELPARAM(geometry.x+geometry.width-1, geometry.y);
                    SendMessageW(window.handle, WM_MOUSEMOVE, MK_LBUTTON, mouse);
                    SendMessageW(window.handle, WM_LBUTTONUP, 0, mouse);
                    exercise_stage = 2;
                }
                if (window.closed) return false;
                caption(true);
                if (window.revision != revision || std::chrono::steady_clock::now()-last_render >= std::chrono::milliseconds(16)) present();
                return !window.closed && window.revision == revision;
            };
            try {
                if (!pump()) throw BruteForceCancelled();
                auto next = live->evaluate(context, offset, pump);
                if (!pump()) throw BruteForceCancelled();
                renderer.replace_field(std::move(next));
                displayed_revision = revision;
                statistics.displayed_offset = offset;
                ++statistics.completed;
                statistics.update_wall_ms.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-update_start).count());
                if (statistics.completed==1) statistics.first_field_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-window_start).count();
                if (live->on_display) live->on_display(offset);
                caption(false);
            } catch (const BruteForceCancelled&) {
                ++statistics.cancelled;
                continue;
            }
        }
        if (window.closed) break;
        const auto size = window.extent();
        if (!size.width || !size.height) { WaitMessage(); continue; }
        present();
        if (live && live->exercise_slider && exercise_stage == 0 && statistics.completed && frames >= 2) {
            if (window.geometry_enabled) {
                const auto rect=comparison_layout(window.extent().width,window.extent().height,{1,1}).mesh;
                const int x=int(rect.x+rect.width/2),y=int(rect.y+rect.height/2);
                SendMessageW(window.handle,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
                SendMessageW(window.handle,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+30,y+15));
                SendMessageW(window.handle,WM_LBUTTONUP,0,MAKELPARAM(x+30,y+15));
                POINT point{x,y}; ClientToScreen(window.handle,&point);
                SendMessageW(window.handle,WM_MOUSEWHEEL,MAKEWPARAM(0,120),MAKELPARAM(point.x,point.y));
            }
            const auto geometry = slider_geometry(window.extent());
            SendMessageW(window.handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(geometry.x, geometry.y));
            exercise_stage = 1;
        }
    }
    renderer.finish_timing(); statistics.memory=context.memory().snapshot();
    if (renderer.timed_frames) { statistics.display_compute_ms=renderer.display_ms/renderer.timed_frames; statistics.frame_gpu_ms=renderer.frame_ms/renderer.timed_frames; }
    if (renderer.submitted_frames) statistics.frame_submission_wall_ms=renderer.frame_wall_ms/renderer.submitted_frames;
    if (live && live->exercise_slider && (statistics.completed < 2 || !statistics.cancelled || statistics.displayed_offset != live->maximum))
        throw std::runtime_error("Slider exercise did not complete its latest request and cancel stale work.");
    if (settings.resize_test && renderer.recreations < 3) throw std::runtime_error("Resize exercise did not recreate all expected swapchains.");
    if ((settings.verify || settings.capture) && renderer.readback_frames == 0) throw std::runtime_error("No GPU images were read back.");
    if (settings.capture && (!live || statistics.completed)) { renderer.capture(*settings.capture); std::cout << (heatmap ? "Heatmap" : "Gradient") << " PPM capture: " << settings.capture->string() << '\n'; }
    std::cout << (heatmap ? "Heatmap" : "Gradient") << " window finished: " << frames << " frames, " << renderer.recreations
              << " swapchain creations, " << renderer.readback_frames << " GPU images read back";
    if (!heatmap) std::cout << ", " << renderer.verified_frames << " gradient images verified";
    std::cout << ".\n";
    if (live) {
        statistics.camera_changes=window.camera_revision;
        std::cout << "Interactive slice updates: " << statistics.completed << " displayed, " << statistics.cancelled << " cancelled";
        if (statistics.completed) std::cout << "; last displayed offset: " << statistics.displayed_offset << " world units";
        else std::cout << "; no completed slice was displayed or exported";
        std::cout << ".\n";
        if (window.geometry_enabled) std::cout<<"Camera changes: "<<statistics.camera_changes<<"; camera input does not request winding updates.\n";
        std::cout<<"First field publication: "<<statistics.first_field_ms<<" ms; display compute mean "<<statistics.display_compute_ms
            <<" ms; GPU frame commands mean "<<statistics.frame_gpu_ms<<" ms; frame submission wall mean "<<statistics.frame_submission_wall_ms<<" ms.\n";
    }
    if (settings.profile) {
        if (settings.profile->has_parent_path()) std::filesystem::create_directories(settings.profile->parent_path());
        const auto& m=statistics.memory; const auto size=renderer.current_extent();
        nlohmann::json profile{{"schema_version",1},{"frames",frames},{"timed_frames",renderer.timed_frames},{"window_extent",{size.width,size.height}},
            {"swapchain_creations",renderer.recreations},{"capture_readback_enabled",settings.capture.has_value() || settings.verify},
            {"first_field_publication_ms",statistics.completed ? nlohmann::json(statistics.first_field_ms) : nlohmann::json(nullptr)},
            {"completed_updates",statistics.completed},{"cancelled_updates",statistics.cancelled},{"update_publication_wall_ms",statistics.update_wall_ms},
            {"display_compute_mean_ms",statistics.display_compute_ms},{"frame_gpu_commands_mean_ms",statistics.frame_gpu_ms},
            {"frame_submission_wall_mean_ms",statistics.frame_submission_wall_ms},{"validation",context.validation_enabled()},
            {"tracked_peak_bytes",m.peak},{"tracked_device_local_peak_bytes",m.device_peak},
            {"tracked_device_local_overhead_excluding_method_inputs_bytes",m.device_overhead_peak},
            {"live_allocations_by_kind_bytes",{{"working",m.by_kind[0]},{"input_mesh",m.by_kind[1]},{"acceleration",m.by_kind[2]},{"display",m.by_kind[3]}}},
            {"estimated_current_swapchain_image_bytes",renderer.swapchain_estimate()},
            {"memory_scope","application VkDeviceMemory only; swapchain estimate separate; driver-private allocations excluded"}};
        if (heatmap) profile["query_resolution"]=heatmap->resolution;
        std::ofstream file(*settings.profile); if (!file) throw std::runtime_error("Cannot create window profile JSON.");
        file<<profile.dump(2)<<'\n'; file.close(); if (!file) throw std::runtime_error("Failed writing window profile JSON.");
        std::cout<<"Window profile JSON: "<<settings.profile->string()<<'\n';
    }
    return statistics;
}
} // namespace

void run_gradient_window(ContextOptions options, ValidationMessages& messages,
                         const std::filesystem::path& shader, const GradientOptions& settings) {
    (void)run_window(std::move(options), messages, shader, settings);
}

void run_heatmap_window(ContextOptions options, ValidationMessages& messages,
                        const std::filesystem::path& shader, const GradientOptions& settings,
                        const std::function<HeatmapData(const VulkanContext&)>& prepare) {
    if (!prepare) throw std::runtime_error("Heatmap window requires a field calculation.");
    if (settings.verify) throw std::runtime_error("Gradient pixel verification requires --gradient.");
    (void)run_window(std::move(options), messages, shader, settings, prepare);
}

InteractiveHeatmapResult run_interactive_heatmap_window(ContextOptions options, ValidationMessages& messages,
    const std::filesystem::path& shader, const GradientOptions& settings, const InteractiveHeatmap& live) {
    if (!live.evaluate || !std::isfinite(live.minimum) || !std::isfinite(live.maximum) ||
        live.minimum >= 0 || live.maximum <= 0 || !std::isfinite(live.maximum-live.minimum) ||
        live.initial.comparison || live.initial.primary_fp64 || settings.verify) throw std::runtime_error("Invalid interactive slice configuration.");
    if (live.exercise_slider && settings.frames < 8) throw std::runtime_error("Slider exercise requires at least eight frames.");
    return run_window(std::move(options), messages, shader, settings, {}, &live);
}
} // namespace winding

#else
namespace winding {
void run_gradient_window(ContextOptions, ValidationMessages&, const std::filesystem::path&, const GradientOptions&) {
    throw std::runtime_error("The gradient window currently supports Windows. Headless modes remain available.");
}
void run_heatmap_window(ContextOptions, ValidationMessages&, const std::filesystem::path&, const GradientOptions&,
                        const std::function<HeatmapData(const VulkanContext&)>&) {
    throw std::runtime_error("The heatmap window currently supports Windows. Headless modes remain available.");
}
InteractiveHeatmapResult run_interactive_heatmap_window(ContextOptions, ValidationMessages&, const std::filesystem::path&,
    const GradientOptions&, const InteractiveHeatmap&) {
    throw std::runtime_error("The interactive heatmap currently supports Windows.");
}
} // namespace winding
#endif
