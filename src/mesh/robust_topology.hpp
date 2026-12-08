#pragma once
#include "mesh/boundary.hpp"

namespace winding {
struct RobustTopology {
    OrientedBoundary boundary;
    // Vertex -> incident-face CSR, then three boundary-record references per
    // face, then signed face incidences of each global boundary record.
    std::vector<std::uint32_t> words;
    std::uint32_t face_edges_offset=0;
    double wall_ms=0;
};
// Metadata only: preserve every vertex ID, face, orientation and edge weight.
RobustTopology robust_topology(const Mesh& mesh);
} // namespace winding
