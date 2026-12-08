#pragma once
#include "algorithms/paper_base/paper_base.hpp"

namespace winding {
// Original warning bits 1/2/4/8/16 are retained as diagnostics. New bits:
// 32 local patch used, 64 direct fallback, 128 patch budget exceeded,
// 256 final result invalid, 512 auxiliary closure check failed,
// 1024 singular common cone chains cancelled before angle evaluation.
struct RobustSample {
    float cone_sum,cone_compensation,patch_sum,patch_compensation;
    float value,minimum_barycentric,patch_cone_sum,patch_cone_compensation;
    std::uint32_t back_hits,front_hits,near_edge_hits,flags;
    std::uint32_t patch_faces,retained_back_hits,retained_front_hits,fallback_faces;
    float original_cone_sum,original_cone_compensation,auxiliary_winding,nearest_t;
};
static_assert(sizeof(RobustSample)==80);
struct RobustOptions : PaperOptions {
    std::uint32_t patch_capacity=64;
    // Negative selects a scale-relative floating-point proximity threshold.
    float proximity_epsilon=-1;
};
struct RobustResult {
    BruteForceResult field;
    std::vector<RobustSample> diagnostics;
    double ray_ms=0,boundary_ms=0,correction_ms=0,fallback_ms=0;
};
struct RobustStatistics {
    RaySceneStatistics scene;
    std::uint64_t oriented_edges=0;
    std::size_t edge_records=0;
    VkDeviceSize topology_bytes=0,boundary_bytes=0;
    double topology_ms=0,upload_ms=0,setup_ms=0;
};
class PaperRobustEvaluator {
public:
    PaperRobustEvaluator(const VulkanContext& context,const Mesh& mesh,const std::filesystem::path& shader);
    ~PaperRobustEvaluator();
    PaperRobustEvaluator(const PaperRobustEvaluator&)=delete;
    PaperRobustEvaluator& operator=(const PaperRobustEvaluator&)=delete;
    RobustResult evaluate(std::span<const Vec3> queries,const RobustOptions& options={});
    const RobustStatistics& statistics() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace winding
