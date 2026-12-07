#include "app/heatmap_run.hpp"
#include "app/slice_motion.hpp"
#include <iostream>
#include <limits>

namespace winding {
namespace {
HeatmapData display_data(const BruteForceRunResult& result, const std::array<double, 2>& extent, Precision precision) {
    HeatmapData data;
    data.resolution = result.resolution; data.physical_extent = extent;
    data.comparison = result.fp64.has_value(); data.primary_fp64 = precision == Precision::fp64;
    data.values.reserve(result.primary.values.size() * (data.comparison ? 2 : 1));
    const auto append = [&](const auto& values) { for (double value : values) data.values.push_back(static_cast<float>(value)); };
    append(result.primary.values);
    if (result.fp64) append(result.fp64->values);
    return data;
}
} // namespace

void run_winding_heatmap(ContextOptions options, ValidationMessages& messages,
    const TestCase& testcase, const Mesh& mesh, std::span<const ExpectedSample> expected,
    const std::filesystem::path& shader_directory, const BruteForceRunOptions& calculation,
    const GradientOptions& window, bool interactive, bool slider_test) {
    const auto shader = shader_directory / "heatmap.comp.spv";
    if (!interactive) {
        run_heatmap_window(std::move(options), messages, shader, window, [&](const VulkanContext& context) {
            return display_data(run_brute_force(context, testcase, mesh, expected, shader_directory, calculation, std::cout),
                                testcase.slice.extent, calculation.precision);
        });
        return;
    }
    const auto motion = slice_motion(testcase.slice, mesh);
    InteractiveHeatmap live;
    live.minimum = motion.minimum; live.maximum = motion.maximum;
    live.exercise_slider = slider_test;
    live.initial.resolution = calculation.resolution.value_or(testcase.slice.resolution);
    live.initial.physical_extent = testcase.slice.extent;
    const auto count = std::uint64_t{live.initial.resolution[0]} * live.initial.resolution[1];
    // Preview allocations are explicit and bounded, independent of window size.
    if (!count || count > 2073600) throw std::runtime_error("Interactive preview supports at most 1920 x 1080 sample points.");
    live.initial.values.assign(static_cast<std::size_t>(count), std::numeric_limits<float>::quiet_NaN());
    std::optional<BruteForceRunResult> candidate, displayed;
    live.evaluate = [&](const VulkanContext& context, double offset, const std::function<bool()>& pump) {
        auto moved = testcase;
        moved.slice = translated_slice(testcase.slice, motion.normal, offset);
        auto computation = calculation;
        computation.quiet = true; computation.output.reset(); computation.keep_going = pump;
        candidate = run_brute_force(context, moved, mesh, {}, shader_directory, computation, std::cout);
        return display_data(*candidate, testcase.slice.extent, Precision::fp32);
    };
    live.on_display = [&](double offset) {
        displayed = std::move(candidate);
        candidate.reset();
        std::cout << "Slice offset " << offset << ": " << displayed->primary.values.size()
                  << " points; GPU winding batches " << displayed->primary.compute_ms << " ms.\n";
    };
    std::cout << "Slice unit normal: [" << motion.normal[0] << ", " << motion.normal[1] << ", " << motion.normal[2] << "]\n";
    (void)run_interactive_heatmap_window(std::move(options), messages, shader, window, live);
    if (calculation.output && displayed) {
        write_winding_csv(*calculation.output, *displayed);
        std::cout << "Last displayed slice saved to " << calculation.output->string() << '\n';
    }
}
} // namespace winding
