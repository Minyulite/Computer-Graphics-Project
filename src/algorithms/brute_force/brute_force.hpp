#pragma once

#include "mesh/mesh.hpp"
#include "vulkan/context.hpp"
#include <filesystem>
#include <span>
#include <functional>
#include <stdexcept>
#include <memory>

namespace winding {
enum class Precision { fp32, fp64 };
struct BruteForceOptions {
    Precision precision = Precision::fp32;
    std::uint32_t query_batch = 2048;
    std::uint32_t face_batch = 128;
    std::uint32_t dispatches_per_submit=64;
    // Called on the submitting thread, outside recording/submission and after
    // completed batches. May process UI input; false discards this whole job.
    std::function<bool()> keep_going;
};
class BruteForceCancelled : public std::runtime_error {
public:
    BruteForceCancelled() : std::runtime_error("Brute-force calculation cancelled.") {}
};
struct BruteForceResult {
    std::vector<double> values;
    // Populated only by the cooperative stable surface kernel, for preserving
    // the corrected methods' raw sum and Kahan compensation diagnostics.
    std::vector<std::array<float,2>> direct_states;
    std::uint64_t dispatches = 0;
    std::uint64_t submissions=0;
    bool workspace_reused=false;
    double upload_ms = 0, compute_ms = 0, download_ms = 0, wall_ms = 0;
};
struct BruteForceStatistics {
    std::uint32_t vertices=0,triangles=0;
    VkDeviceSize geometry_bytes=0;
    double setup_ms=0,upload_ms=0;
};
class BruteForceEvaluator {
public:
    BruteForceEvaluator(const VulkanContext& context,const Mesh& mesh,const std::filesystem::path& shader,Precision precision=Precision::fp32,bool cooperative_stable=false);
    ~BruteForceEvaluator();
    BruteForceEvaluator(const BruteForceEvaluator&)=delete;
    BruteForceEvaluator& operator=(const BruteForceEvaluator&)=delete;
    BruteForceResult evaluate(std::span<const Vec3> queries,const BruteForceOptions& options={});
    const BruteForceStatistics& statistics() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

Vec3 fp32_coordinates(const Vec3& value);
BruteForceResult brute_force(const VulkanContext& context, const Mesh& mesh, std::span<const Vec3> queries,
                             const std::filesystem::path& shader, const BruteForceOptions& options = {});
} // namespace winding
