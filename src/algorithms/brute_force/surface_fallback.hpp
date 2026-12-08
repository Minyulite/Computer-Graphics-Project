#pragma once
#include "algorithms/brute_force/brute_force.hpp"
#include <cmath>
namespace winding {
// The host schedules only observed GPU flags; all angles and sums remain GPU work.
template<class Result,class Options> void resolve_surface_fallback(BruteForceEvaluator& evaluator,std::span<const Vec3> queries,
    Result& result,const Options& options) {
    std::vector<Vec3> compact; std::vector<std::size_t> slots;
    for (std::size_t i=0;i<result.diagnostics.size();++i) {
        if (options.keep_going && i%4096==0 && !options.keep_going()) throw BruteForceCancelled();
        if (result.diagnostics[i].flags&64U) { compact.push_back(queries[i]); slots.push_back(i); }
    }
    if (compact.empty()) return;
    BruteForceOptions o; o.query_batch=1024; o.face_batch=256;
    o.dispatches_per_submit=options.dispatches_per_submit; o.keep_going=options.keep_going;
    auto direct=evaluator.evaluate(compact,o);
    for (std::size_t j=0;j<slots.size();++j) {
        const auto i=slots[j]; auto& s=result.diagnostics[i];
        s.cone_sum=direct.direct_states[j][0];
        if constexpr(requires { s.cone_compensation; }) s.cone_compensation=direct.direct_states[j][1];
        else s.compensation=direct.direct_states[j][1];
        s.value=float(direct.values[j]); s.fallback_faces=evaluator.statistics().triangles;
        if (!std::isfinite(s.value)) s.flags|=256U;
        result.field.values[i]=s.value;
    }
    result.field.compute_ms+=direct.compute_ms; result.fallback_ms+=direct.compute_ms;
    result.field.upload_ms+=direct.upload_ms; result.field.download_ms+=direct.download_ms;
    result.field.dispatches+=direct.dispatches; result.field.submissions+=direct.submissions;
    result.field.workspace_reused=result.field.workspace_reused && direct.workspace_reused;
}
}
