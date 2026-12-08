#pragma once
#include "mesh/mesh.hpp"
#include "vulkan/context.hpp"
#include <memory>
#include <span>

namespace winding {
struct Ray {
    Vec3 origin{}, direction{};
    float t_min = 1e-4f, t_max = 1000.0f;
};
// Counters describe observed candidates. A near-edge warning cannot detect an
// intersection which traversal omitted entirely. flags bit 0 = budget exceeded;
// bit 1 = unexpected candidate type. Nonzero flags mean incomplete/invalid data.
struct RayHit {
    std::uint32_t intersections, front_faces, back_faces, near_edge;
    float nearest_t, nearest_u, nearest_v, minimum_barycentric; // Last component is minimum over all observed hits.
    std::uint32_t nearest_primitive, flags, reserved0, reserved1;
};
static_assert(sizeof(RayHit) == 48);
struct RayQueryOptions {
    std::uint32_t query_batch = 64, candidate_limit = 65536;
    float barycentric_epsilon = 1e-5f;
};
struct RayQueryResult {
    std::vector<RayHit> hits;
    std::uint64_t dispatches = 0;
    double upload_ms = 0, compute_ms = 0, download_ms = 0, wall_ms = 0;
};
struct RaySceneStatistics {
    std::uint32_t vertices = 0, triangles = 0;
    VkDeviceSize storage_bytes = 0, scratch_bytes = 0, temporary_bytes = 0;
    VkDeviceSize geometry_bytes = 0;
    double upload_ms = 0, blas_ms = 0, tlas_ms = 0, wall_ms = 0;
};
// Immutable one-mesh BLAS + one identity-instance TLAS. The context must
// outlive this object; callers serialize submissions to its shared queue.
class RayScene {
public:
    RayScene(const VulkanContext& context, const Mesh& mesh,MemoryKind geometry_kind=MemoryKind::input_mesh);
    ~RayScene();
    RayScene(const RayScene&) = delete;
    RayScene& operator=(const RayScene&) = delete;
    const RaySceneStatistics& statistics() const;
    VkAccelerationStructureKHR tlas() const;
    VkDescriptorBufferInfo vertex_data() const; // vec4 FP32 records.
    VkDescriptorBufferInfo index_data() const; // Flat uint32 indices, three per face.
    RayQueryResult trace(std::span<const Ray> rays, const std::filesystem::path& shader,
                          const RayQueryOptions& options = {}) const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace winding
