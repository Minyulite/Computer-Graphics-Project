#include "mesh/boundary.hpp"
#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <unordered_map>

namespace winding {
OrientedBoundary oriented_boundary(const Mesh& mesh) {
    const auto start=std::chrono::steady_clock::now();
    if (mesh.vertices.size()>UINT32_MAX || mesh.triangles.size()>UINT32_MAX) throw std::runtime_error("Boundary extraction exceeds 32-bit mesh indexing.");
    std::unordered_map<std::uint64_t,std::int64_t> counts;
    counts.reserve(mesh.triangles.size()*3);
    for (const auto& f : mesh.triangles) {
        for (auto i : f) if (i>=mesh.vertices.size()) throw std::runtime_error("Boundary face index exceeds vertex count.");
        for (std::size_t j=0;j<3;++j) {
            const auto a=f[j], b=f[(j+1)%3];
            if (a==b) continue;
            const auto low=std::min(a,b), high=std::max(a,b);
            counts[(std::uint64_t{low}<<32)|high] += a==low ? 1 : -1;
        }
    }
    std::vector<std::pair<std::uint64_t,std::int64_t>> ordered;
    for (const auto& item : counts) if (item.second) ordered.push_back(item);
    std::sort(ordered.begin(),ordered.end());
    OrientedBoundary result;
    for (const auto& [key,count] : ordered) {
        const auto a=static_cast<std::uint32_t>(key>>32), b=static_cast<std::uint32_t>(key);
        const auto multiplicity=static_cast<std::uint64_t>(count>0 ? count : -count);
        if (multiplicity>UINT32_MAX) throw std::runtime_error("Boundary edge multiplicity exceeds 32 bits.");
        result.edges.push_back({count>0 ? a:b,count>0 ? b:a,static_cast<std::uint32_t>(multiplicity),0});
        result.oriented_edges += multiplicity;
    }
    result.wall_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    return result;
}
} // namespace winding
