#pragma once
#include "algorithms/surface_distance/surface_distance.hpp"
#include "algorithms/paper_robust/paper_robust.hpp"
#include "algorithms/ray_retry/ray_retry.hpp"
#include <optional>

namespace winding {
inline constexpr double target_mae=1e-4,target_agreement=.9999;
struct AccuracyMetrics {
    std::size_t total=0,selected=0,excluded=0,finite_pairs=0;
    std::size_t nonfinite_values=0,nonfinite_reference=0,nonfinite_errors=0,agreements=0;
    std::optional<double> mae,max_error,agreement;
    bool passed=false;
};
AccuracyMetrics accuracy_metrics(std::span<const double> values,std::span<const double> reference,
    std::span<const DistanceSample> mask,bool filtered,double classification_threshold);

struct WorkCounters {
    std::uint64_t queries=0,warnings=0,invalid_values=0,patch_queries=0,patch_faces=0,max_patch_faces=0;
    std::uint64_t retried_queries=0,accepted_retry_queries=0,extra_retry_rays=0,exhausted_queries=0,max_attempts=0;
    std::uint64_t fallback_queries=0,fallback_faces=0;
    // These totals are available only in ray_retry diagnostics. The robust
    // method's additional local-patch rays cannot be inferred from its CSV.
    std::optional<std::uint64_t> main_rays,counted_candidates;
};
WorkCounters work_counters(std::span<const double> values,std::span<const DistanceSample> mask,bool filtered,
    std::span<const RobustSample> robust={},std::span<const RetrySample> retry={});
} // namespace winding
