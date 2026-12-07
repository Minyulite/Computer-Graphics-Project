#pragma once
#include "app/testcase.hpp"
#include "evaluation/metrics.hpp"
#include <map>

namespace winding {
struct EvaluationOptions {
    bool slice=false;
    std::optional<std::array<std::uint32_t,2>> resolution;
    std::optional<std::filesystem::path> output;
    std::function<bool()> keep_going;
};
struct MethodEvaluation {
    std::string method;
    BruteForceResult field;
    std::vector<RobustSample> robust;
    std::vector<RetrySample> retry;
    AccuracyMetrics raw,filtered;
    WorkCounters all_work,eligible_work;
    double setup_ms=0;
    std::map<std::string,double> gpu_phases;
};
struct EvaluationResult {
    std::vector<Vec3> queries;
    std::array<std::uint32_t,2> resolution{};
    DistanceResult distances;
    BruteForceResult reference;
    std::vector<double> expected;
    std::optional<AccuracyMetrics> expected_raw,expected_filtered;
    std::array<MethodEvaluation,2> methods;
    bool passed=false;
};
// Computes distance/mask before winding. Does not drop excluded rows or suppress
// invalid values. A failed/empty evaluation is returned and exported for review.
EvaluationResult evaluate_case(const VulkanContext& context,const TestCase& testcase,const Mesh& mesh,
    std::span<const ExpectedSample> expected,const std::filesystem::path& shaders,const EvaluationOptions& options,
    std::ostream& output);
} // namespace winding
