#include "evaluation/metrics.hpp"
#include <algorithm>
#include <cmath>

namespace winding {
namespace {
void validate_mask(std::size_t count,std::span<const DistanceSample> mask) {
    if (count!=mask.size()) throw std::runtime_error("Evaluation mask/value counts disagree.");
    for (const auto& s:mask) if (s.excluded>1 || s.flags || !std::isfinite(s.distance) || s.distance<0)
        throw std::runtime_error("Evaluation requires a valid distance-only mask.");
}
}
AccuracyMetrics accuracy_metrics(std::span<const double> values,std::span<const double> reference,
    std::span<const DistanceSample> mask,bool filtered,double threshold) {
    validate_mask(values.size(),mask);
    if (values.size()!=reference.size() || !std::isfinite(threshold)) throw std::runtime_error("Invalid accuracy comparison.");
    AccuracyMetrics r; r.total=values.size(); long double total=0; double maximum=0;
    for (std::size_t i=0;i<values.size();++i) {
        if (filtered && mask[i].excluded) { ++r.excluded; continue; }
        ++r.selected;
        const bool valid=std::isfinite(values[i]),valid_reference=std::isfinite(reference[i]);
        if (!valid) ++r.nonfinite_values;
        if (!valid_reference) ++r.nonfinite_reference;
        if (!valid || !valid_reference) continue;
        if ((values[i]>threshold)==(reference[i]>threshold)) ++r.agreements;
        const double error=std::abs(values[i]-reference[i]);
        if (!std::isfinite(error)) { ++r.nonfinite_errors; continue; }
        total+=error; maximum=std::max(maximum,error); ++r.finite_pairs;
    }
    if (r.finite_pairs) { r.mae=static_cast<double>(total/r.finite_pairs); r.max_error=maximum; }
    if (r.selected) r.agreement=static_cast<double>(r.agreements)/static_cast<double>(r.selected);
    r.passed=r.selected!=0 && r.finite_pairs==r.selected && *r.mae<=target_mae && *r.agreement>=target_agreement;
    return r;
}
WorkCounters work_counters(std::span<const double> values,std::span<const DistanceSample> mask,bool filtered,
    std::span<const RobustSample> robust,std::span<const RetrySample> retry) {
    if (!mask.empty() || filtered) validate_mask(values.size(),mask);
    if ((!robust.empty() && robust.size()!=values.size()) || (!retry.empty() && retry.size()!=values.size()) ||
        (!robust.empty() && !retry.empty())) throw std::runtime_error("Invalid evaluation diagnostic counts.");
    WorkCounters r;
    if (!retry.empty()) { r.main_rays=0; r.counted_candidates=0; }
    for (std::size_t i=0;i<values.size();++i) {
        if (filtered && mask[i].excluded) continue;
        ++r.queries; if (!std::isfinite(values[i])) ++r.invalid_values;
        std::uint32_t flags=0;
        if (!robust.empty()) {
            const auto& s=robust[i]; flags=s.flags;
            if (flags&32U) ++r.patch_queries;
            r.patch_faces+=s.patch_faces; r.max_patch_faces=std::max<std::uint64_t>(r.max_patch_faces,s.patch_faces);
            r.fallback_faces+=s.fallback_faces;
        }
        if (!retry.empty()) {
            const auto& s=retry[i]; flags=s.flags;
            if (!s.attempts) throw std::runtime_error("Retry diagnostics have no primary attempt.");
            if (s.attempts>1) ++r.retried_queries;
            if (flags&32U) ++r.accepted_retry_queries;
            if (flags&128U) ++r.exhausted_queries;
            r.extra_retry_rays+=s.attempts-1; *r.main_rays+=s.attempts; *r.counted_candidates+=s.total_candidates;
            r.max_attempts=std::max<std::uint64_t>(r.max_attempts,s.attempts); r.fallback_faces+=s.fallback_faces;
        }
        if (flags&31U) ++r.warnings;
        if (flags&64U) ++r.fallback_queries;
    }
    return r;
}
} // namespace winding
