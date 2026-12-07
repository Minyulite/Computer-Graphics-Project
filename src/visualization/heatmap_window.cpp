#include "visualization/heatmap_window.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace winding {
void validate_heatmap(const HeatmapData& data) {
    const auto count = std::uint64_t{data.resolution[0]} * data.resolution[1];
    const auto panes = data.comparison ? 2U : 1U;
    if (!count || count > UINT32_MAX / panes || count * panes != data.values.size()) {
        throw std::runtime_error("Heatmap dimensions must match one or two complete fields.");
    }
    for (double length : data.physical_extent) {
        if (!std::isfinite(length) || length <= 0) throw std::runtime_error("Heatmap physical extents must be positive and finite.");
    }
    const double aspect = data.physical_extent[0] / data.physical_extent[1];
    if (!std::isfinite(aspect) || aspect <= 0) throw std::runtime_error("Heatmap aspect ratio is not representable.");
    if (data.comparison && data.primary_fp64) throw std::runtime_error("Comparison heatmaps require primary FP32 and secondary FP64.");
}

HeatmapParameters heatmap_parameters(const HeatmapData& data, VkExtent2D window) {
    validate_heatmap(data);
    const auto panes = data.comparison ? 2U : 1U;
    const auto pane_width = window.width / panes;
    HeatmapParameters p{data.resolution[0], data.resolution[1], panes, data.primary_fp64 ? 1U : 0U,
                        0, 0, 0, 0, 0, 0, 1};
    if (!pane_width || !window.height) return p;
    const auto header = std::min(32U, window.height / 5);
    const auto footer = std::min(44U, window.height / 4);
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
