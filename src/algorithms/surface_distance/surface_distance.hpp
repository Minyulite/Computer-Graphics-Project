#pragma once
#include "algorithms/brute_force/brute_force.hpp"

namespace winding {
struct DistanceSample {
    double distance;
    std::uint32_t excluded,flags;
};
static_assert(sizeof(DistanceSample)==16);
struct DistanceOptions {
    double exclusion_distance=0;
    std::uint32_t query_batch=64,face_batch=1024;
    std::function<bool()> keep_going;
};
struct DistanceResult {
    std::vector<DistanceSample> samples;
    std::uint64_t dispatches=0;
    double upload_ms=0,compute_ms=0,download_ms=0,wall_ms=0;
};
// Exhaustive unsigned triangle distance in Vulkan FP64, on effective FP32 inputs.
// Degenerate faces contribute their segments/points. Exclude distance <= epsilon.
DistanceResult surface_distances(const VulkanContext& context,const Mesh& mesh,
    std::span<const Vec3> queries,const std::filesystem::path& shader,const DistanceOptions& options={});
} // namespace winding
