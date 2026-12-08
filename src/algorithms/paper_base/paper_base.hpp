#pragma once
#include "algorithms/brute_force/brute_force.hpp"
#include "algorithms/ray_query/ray_scene.hpp"
#include "mesh/boundary.hpp"
#include <memory>

namespace winding {
struct PaperSample {
    float cone_sum, compensation, value, minimum_barycentric;
    std::uint32_t back_hits, front_hits, near_edge_hits, flags;
};
static_assert(sizeof(PaperSample)==32);
// Flags: 1 truncated ray, 2 unexpected candidate, 4 singular cone,
// 8 near-edge ray warning (raw value retained), 16 t=0 surface warning.
struct PaperOptions {
    Vec3 direction{1,0,0};
    std::uint32_t query_batch=4096, edge_batch=1024, candidate_limit=65536;
    std::uint32_t readback_batch=65536;
    std::uint32_t dispatches_per_submit=64;
    float barycentric_epsilon=1e-5f;
    std::function<bool()> keep_going;
};
struct PaperResult {
    BruteForceResult field;
    std::vector<PaperSample> diagnostics;
};
struct PaperStatistics {
    RaySceneStatistics scene;
    std::uint64_t oriented_edges=0;
    std::size_t edge_records=0;
    double boundary_ms=0, edge_upload_ms=0, setup_ms=0;
};
// The base formulation only. This mode has no auxiliary correction or retries.
// Cache this object across slice movement; the context must outlive it.
class PaperEvaluator {
public:
    PaperEvaluator(const VulkanContext& context, const Mesh& mesh, const std::filesystem::path& shader);
    ~PaperEvaluator();
    PaperEvaluator(const PaperEvaluator&)=delete;
    PaperEvaluator& operator=(const PaperEvaluator&)=delete;
    PaperResult evaluate(std::span<const Vec3> queries, const PaperOptions& options={});
    const PaperStatistics& statistics() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace winding
