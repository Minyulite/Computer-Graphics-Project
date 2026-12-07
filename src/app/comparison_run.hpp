#pragma once
#include "app/brute_force_run.hpp"
#include "visualization/gradient_window.hpp"

namespace winding {
void run_comparison_viewer(ContextOptions options,ValidationMessages& messages,const TestCase& testcase,const Mesh& mesh,
    const std::filesystem::path& shaders,const WindingRunOptions& calculation,const GradientOptions& window,
    bool slider_test,float error_max);
} // namespace winding
