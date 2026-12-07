#pragma once
#include "app/testcase.hpp"
#include "algorithms/brute_force/brute_force.hpp"
#include <iosfwd>

namespace winding {
struct BruteForceRunOptions {
    bool slice = false, compare_fp64 = false;
    Precision precision = Precision::fp32;
    std::optional<std::array<std::uint32_t, 2>> resolution;
    std::optional<std::filesystem::path> output;
};
struct BruteForceRunResult {
    std::array<std::uint32_t, 2> resolution{}; // Zero for saved-sample mode.
    BruteForceResult primary;
    std::optional<BruteForceResult> fp64;
};
BruteForceRunResult run_brute_force(const VulkanContext& context, const TestCase& testcase, const Mesh& mesh,
                     std::span<const ExpectedSample> expected, const std::filesystem::path& shader_directory,
                     const BruteForceRunOptions& options, std::ostream& output);
} // namespace winding
