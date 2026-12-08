#pragma once

#include "visualization/gradient_window.hpp"
#include <array>
#include <functional>
#include <vector>
#include <memory>

namespace winding {
struct ComparisonGeometry;
// Each field is row-major, with row zero at the negative-v side of the slice.
// Display conversion to float does not change the numerical reference or CSV.
struct HeatmapData {
    std::array<std::uint32_t, 2> resolution{};
    std::array<double, 2> physical_extent{};
    std::vector<float> values; // Primary field, optionally followed by FP64.
    bool comparison = false;
    bool primary_fp64 = false;
    bool paper_base = false;
    bool paper_robust = false;
    bool ray_retry = false;
    bool ready=true; // Uncomputed placeholders have a separate loading display.
    std::shared_ptr<const ComparisonGeometry> geometry; // Enables 3D + two methods + absolute difference.
    std::array<std::uint32_t,2> methods{0,1}; // 0 brute force, 1 robust, 2 retry, 3 uncorrected base.
    float error_max=1e-4f;
    double displayed_offset=0;
    // Released before the window's Vulkan context, after renderer teardown.
    std::shared_ptr<void> resource_owner;
    bool slider = false;
    std::uint32_t slider_position = 0; // 0..65535, display only.
};

struct HeatmapParameters {
    std::uint32_t width, height, panes, primary_fp64;
    std::uint32_t plot_x, plot_y, plot_width, plot_height;
    std::uint32_t bar_y, bar_height, font_scale, slider_enabled;
    std::uint32_t slider_x, slider_y, slider_width, slider_position;
};
static_assert(sizeof(HeatmapParameters) == 64);

void validate_heatmap(const HeatmapData& data);
HeatmapParameters heatmap_parameters(const HeatmapData& data, VkExtent2D window);
struct SliderGeometry { std::uint32_t x, y, width; };
SliderGeometry slider_geometry(VkExtent2D window);

struct InteractiveHeatmap {
    HeatmapData initial;
    double minimum = 0, maximum = 0;
    bool exercise_slider = false;
    // Called after the loading frame. Returned resources live inside the
    // window, including across cancellations, and are released before context.
    std::function<std::shared_ptr<void>(const VulkanContext&)> prepare_resources;
    std::function<HeatmapData(const VulkanContext&, double, const std::function<bool()>&)> evaluate;
    std::function<void(double)> on_display;
};
struct InteractiveHeatmapResult {
    std::uint32_t completed = 0, cancelled = 0;
    std::uint32_t camera_changes = 0;
    double displayed_offset = 0;
    double first_field_ms=0,display_compute_ms=0,frame_gpu_ms=0,frame_submission_wall_ms=0;
    std::vector<double> update_wall_ms;
    MemorySnapshot memory;
};
InteractiveHeatmapResult run_interactive_heatmap_window(ContextOptions options, ValidationMessages& messages,
    const std::filesystem::path& shader, const GradientOptions& window, const InteractiveHeatmap& live);

// Prepare runs once after device creation. Subsequent window frames recolor
// and present those samples; they do not rerun winding-number evaluation.
void run_heatmap_window(ContextOptions options, ValidationMessages& messages,
                        const std::filesystem::path& shader, const GradientOptions& window,
                        const std::function<HeatmapData(const VulkanContext&)>& prepare);
} // namespace winding
