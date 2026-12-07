#pragma once

#include "visualization/gradient_window.hpp"
#include <array>
#include <functional>
#include <vector>

namespace winding {
// Each field is row-major, with row zero at the negative-v side of the slice.
// Display conversion to float does not change the numerical reference or CSV.
struct HeatmapData {
    std::array<std::uint32_t, 2> resolution{};
    std::array<double, 2> physical_extent{};
    std::vector<float> values; // Primary field, optionally followed by FP64.
    bool comparison = false;
    bool primary_fp64 = false;
};

struct HeatmapParameters {
    std::uint32_t width, height, panes, primary_fp64;
    std::uint32_t plot_x, plot_y, plot_width, plot_height;
    std::uint32_t bar_y, bar_height, font_scale, padding = 0;
};
static_assert(sizeof(HeatmapParameters) == 48);

void validate_heatmap(const HeatmapData& data);
HeatmapParameters heatmap_parameters(const HeatmapData& data, VkExtent2D window);

// Prepare runs once after device creation. Subsequent window frames recolor
// and present those samples; they do not rerun winding-number evaluation.
void run_heatmap_window(ContextOptions options, ValidationMessages& messages,
                        const std::filesystem::path& shader, const GradientOptions& window,
                        const std::function<HeatmapData(const VulkanContext&)>& prepare);
} // namespace winding
