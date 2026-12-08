#pragma once
#include "app/testcase.hpp"
#include "algorithms/brute_force/brute_force.hpp"
#include "algorithms/paper_base/paper_base.hpp"
#include "algorithms/paper_robust/paper_robust.hpp"
#include "algorithms/ray_retry/ray_retry.hpp"
#include <iosfwd>

namespace winding {
enum class WindingMethod { brute_force, paper_base, paper_robust, ray_retry };
struct WindingRunOptions {
    WindingMethod method=WindingMethod::brute_force;
    BruteForceEvaluator* brute_evaluator=nullptr;
    PaperEvaluator* paper_evaluator=nullptr; // Optional cache for the live view.
    PaperRobustEvaluator* robust_evaluator=nullptr;
    RayRetryEvaluator* retry_evaluator=nullptr;
    bool slice = false, compare_fp64 = false;
    Precision precision = Precision::fp32;
    std::optional<std::array<std::uint32_t, 2>> resolution;
    std::optional<std::filesystem::path> output;
    bool quiet = false;
    std::function<bool()> keep_going;
};
struct WindingRunResult {
    std::array<std::uint32_t, 2> resolution{}; // Zero for saved-sample mode.
    std::vector<Vec3> queries;
    BruteForceResult primary;
    std::optional<BruteForceResult> fp64;
    std::vector<PaperSample> paper_diagnostics;
    std::vector<RobustSample> robust_diagnostics;
    std::vector<RetrySample> retry_diagnostics;
};
void write_winding_csv(const std::filesystem::path& path, const WindingRunResult& result);
WindingRunResult run_winding(const VulkanContext& context, const TestCase& testcase, const Mesh& mesh,
                     std::span<const ExpectedSample> expected, const std::filesystem::path& shader_directory,
                     const WindingRunOptions& options, std::ostream& output);
} // namespace winding
