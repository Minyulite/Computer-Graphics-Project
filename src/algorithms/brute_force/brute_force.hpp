#pragma once

#include "mesh/mesh.hpp"
#include "vulkan/context.hpp"
#include <filesystem>
#include <span>

namespace winding {
enum class Precision { fp32, fp64 };
struct BruteForceOptions {
    Precision precision = Precision::fp32;
    std::uint32_t query_batch = 256;
    std::uint32_t face_batch = 1024;
};
struct BruteForceResult {
    std::vector<double> values;
    std::uint64_t dispatches = 0;
    double upload_ms = 0, compute_ms = 0, download_ms = 0, wall_ms = 0;
};

Vec3 fp32_coordinates(const Vec3& value);
BruteForceResult brute_force(const VulkanContext& context, const Mesh& mesh, std::span<const Vec3> queries,
                             const std::filesystem::path& shader, const BruteForceOptions& options = {});
} // namespace winding
