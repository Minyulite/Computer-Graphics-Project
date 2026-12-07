#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace winding {

using Vec3 = std::array<double, 3>;
using Triangle = std::array<std::uint32_t, 3>;

struct Mesh {
    std::vector<Vec3> vertices;
    std::vector<Triangle> triangles;
};

struct MeshStatistics {
    std::size_t edges = 0;
    std::uint64_t boundary_edges = 0; // Sum of absolute oriented edge-use imbalances.
    std::size_t edges_used_once = 0;
    std::size_t non_manifold_edges = 0;
    std::size_t orientation_inconsistent_edges = 0;
    std::size_t degenerate_faces = 0;
    std::int64_t euler_characteristic = 0;
    double boundary_ratio = 0.0;
    double signed_volume = 0.0;
    Vec3 minimum{};
    Vec3 maximum{};
};

// Read the documented v/f-only triangle subset; never weld, reorient, or rescale.
Mesh load_obj(const std::filesystem::path& path);
MeshStatistics analyze_mesh(const Mesh& mesh);

} // namespace winding
