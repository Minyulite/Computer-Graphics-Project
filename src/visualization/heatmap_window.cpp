#include "visualization/heatmap_window.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace winding {
SliderGeometry slider_geometry(VkExtent2D window) {
    const auto margin = std::min(24U, window.width / 8);
    return {margin, window.height - std::min(24U, window.height / 6), window.width - 2*margin};
}
void validate_heatmap(const HeatmapData& data) {
    const auto count = std::uint64_t{data.resolution[0]} * data.resolution[1];
    const auto panes = data.geometry ? 3U : data.comparison ? 2U : 1U;
    if (!count || count > UINT32_MAX / panes || count * panes != data.values.size()) {
        throw std::runtime_error("Heatmap dimensions must match one or two complete fields.");
    }
    for (double length : data.physical_extent) {
        if (!std::isfinite(length) || length <= 0) throw std::runtime_error("Heatmap physical extents must be positive and finite.");
    }
    const double aspect = data.physical_extent[0] / data.physical_extent[1];
    if (!std::isfinite(aspect) || aspect <= 0) throw std::runtime_error("Heatmap aspect ratio is not representable.");
    if (data.comparison && data.primary_fp64) throw std::runtime_error("Comparison heatmaps require primary FP32 and secondary FP64.");
    if (data.paper_base && data.primary_fp64) throw std::runtime_error("Paper-base display requires FP32 values.");
    if (data.paper_robust && (data.primary_fp64 || data.paper_base)) throw std::runtime_error("Paper-robust display requires its own FP32 primary field.");
    if (data.ray_retry && (data.primary_fp64 || data.paper_base || data.paper_robust)) throw std::runtime_error("Ray-retry display requires its own FP32 primary field.");
    if (data.geometry && (data.comparison || data.primary_fp64 || data.paper_base || data.paper_robust || data.ray_retry ||
        !std::isnormal(data.error_max) || data.error_max<=0 || !std::isfinite(data.displayed_offset) ||
        data.methods[0]>3 || data.methods[1]>3 || data.methods[0]==data.methods[1]))
        throw std::runtime_error("Invalid research comparison field metadata.");
}

HeatmapParameters heatmap_parameters(const HeatmapData& data, VkExtent2D window) {
    validate_heatmap(data);
    const auto panes = data.comparison ? 2U : 1U;
    const auto pane_width = window.width / panes;
    HeatmapParameters p{};
    p.width = data.resolution[0]; p.height = data.resolution[1]; p.panes = panes;
    p.primary_fp64 = data.ray_retry ? 4U : data.paper_robust ? 3U : data.paper_base ? 2U : data.primary_fp64 ? 1U : 0U;
    if (!data.ready) p.primary_fp64|=0x80000000U;
    p.slider_enabled = data.slider ? 1U : 0U;
    p.slider_position = data.slider_position;
    const auto slider = slider_geometry(window);
    p.slider_x = slider.x; p.slider_y = slider.y; p.slider_width = slider.width;
    if (!pane_width || !window.height) return p;
    const auto header = std::min(32U, window.height / 5);
    const auto footer = std::min(data.slider ? 84U : 44U, window.height / (data.slider ? 3U : 4U));
    const auto margin = std::min(16U, pane_width / 8);
    const auto available_width = pane_width - 2 * margin;
    const auto available_height = window.height - header - footer;
    const double aspect = data.physical_extent[0] / data.physical_extent[1];
    const double width = std::min(double(available_width), double(available_height) * aspect);
    const double height = std::min(double(available_height), double(available_width) / aspect);
    p.plot_width = std::clamp(static_cast<std::uint32_t>(width), 1U, available_width);
    p.plot_height = std::clamp(static_cast<std::uint32_t>(height), 1U, available_height);
    p.plot_x = (pane_width - p.plot_width) / 2;
    p.plot_y = header + (available_height - p.plot_height) / 2;
    p.bar_y = window.height - footer + std::min(4U, footer / 4);
    p.bar_height = std::min(12U, footer / 3);
    p.font_scale = window.height >= 300 && pane_width >= 160 ? 2U : 1U;
    return p;
}
} // namespace winding
