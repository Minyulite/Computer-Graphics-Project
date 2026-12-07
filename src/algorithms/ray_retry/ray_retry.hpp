#pragma once
#include "algorithms/paper_base/paper_base.hpp"

namespace winding {
// Reason bits 1/2/4/8/16 retain traversal/cone/barycentric/proximity warnings.
// Status bits: 32 accepted after retry, 64 direct fallback, 128 retries exhausted,
// 256 final value invalid, 1024 at least one retry ray was actually traced.
struct RetrySample {
    float cone_sum,compensation,value,minimum_barycentric;
    std::uint32_t back_hits,front_hits,near_edge_hits,attempt_flags;
    std::uint32_t attempts,total_candidates,warning_flags,primary_flags;
    std::uint32_t direction_index,fallback_faces,flags;
    float nearest_t;
};
static_assert(sizeof(RetrySample)==64);
struct RetryOptions : PaperOptions {
    std::uint32_t max_retries=2;
    std::vector<Vec3> directions{{.40824829,.577350269,.707106781},{.620173673,.277350098,.733799386}};
    float proximity_epsilon=-1; // Same scale-relative guard as paper_robust.
};
struct RetryResult {
    BruteForceResult field;
    std::vector<RetrySample> diagnostics;
    double trace_ms=0,cone_ms=0,decision_ms=0,fallback_ms=0;
};
// No incidence table or local auxiliary patch is built by this variant.
class RayRetryEvaluator {
public:
    RayRetryEvaluator(const VulkanContext& context,const Mesh& mesh,const std::filesystem::path& shader);
    ~RayRetryEvaluator();
    RayRetryEvaluator(const RayRetryEvaluator&)=delete;
    RayRetryEvaluator& operator=(const RayRetryEvaluator&)=delete;
    RetryResult evaluate(std::span<const Vec3> queries,const RetryOptions& options={});
    const PaperStatistics& statistics() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace winding
