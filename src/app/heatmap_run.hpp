#pragma once
#include "app/brute_force_run.hpp"
#include "visualization/heatmap_window.hpp"

namespace winding {
void run_winding_heatmap(ContextOptions options, ValidationMessages& messages,
    const TestCase& testcase, const Mesh& mesh, std::span<const ExpectedSample> expected,
    const std::filesystem::path& shader_directory, const BruteForceRunOptions& calculation,
    const GradientOptions& window, bool interactive, bool slider_test);
} // namespace winding
