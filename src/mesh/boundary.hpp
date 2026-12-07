#pragma once
#include "mesh/mesh.hpp"

namespace winding {
struct BoundaryEdge {
    std::uint32_t from, to, multiplicity, padding = 0;
};
static_assert(sizeof(BoundaryEdge)==16);
struct OrientedBoundary {
    std::vector<BoundaryEdge> edges;
    std::uint64_t oriented_edges = 0;
    double wall_ms = 0;
};
// Preserve vertex IDs and signed edge multiplicity, including non-manifolds.
// Each output edge follows M's orientation; the closing cone reverses it.
OrientedBoundary oriented_boundary(const Mesh& mesh);
} // namespace winding
