#include "mesh/robust_topology.hpp"
#include <algorithm>
#include <chrono>
#include <limits>
#include <stdexcept>
#include <unordered_map>

namespace winding {
namespace {
std::uint64_t key(std::uint32_t a,std::uint32_t b) {
    return (std::uint64_t{std::min(a,b)}<<32)|std::max(a,b);
}
}
RobustTopology robust_topology(const Mesh& mesh) {
    const auto start=std::chrono::steady_clock::now();
    if (mesh.vertices.empty() || mesh.triangles.empty() || mesh.triangles.size()>INT32_MAX ||
        mesh.vertices.size()+std::uint64_t{12}*mesh.triangles.size()+1>UINT32_MAX)
        throw std::runtime_error("Robust topology exceeds 32-bit metadata limits.");
    RobustTopology result;
    result.boundary=oriented_boundary(mesh);
    const auto vertices=static_cast<std::uint32_t>(mesh.vertices.size());
    const auto faces=static_cast<std::uint32_t>(mesh.triangles.size());
    std::vector<std::uint32_t> counts(vertices,0);
    for (const auto& face : mesh.triangles) for (auto v : face) ++counts[v];
    result.face_edges_offset=vertices+1+3*faces;
    result.words.resize(result.face_edges_offset+3*faces,UINT32_MAX);
    std::uint32_t cursor=vertices+1;
    for (std::uint32_t v=0;v<vertices;++v) { result.words[v]=cursor; cursor+=counts[v]; }
    result.words[vertices]=cursor;
    std::vector<std::uint32_t> positions(result.words.begin(),result.words.begin()+vertices);
    for (std::uint32_t f=0;f<faces;++f) for (auto v : mesh.triangles[f]) result.words[positions[v]++]=f;
    std::unordered_map<std::uint64_t,std::uint32_t> boundary_index;
    for (std::uint32_t e=0;e<result.boundary.edges.size();++e) {
        const auto& edge=result.boundary.edges[e]; boundary_index.emplace(key(edge.from,edge.to),e);
    }
    std::vector<std::vector<std::array<std::uint32_t,2>>> incidences(result.boundary.edges.size());
    for (std::uint32_t f=0;f<faces;++f) {
        const auto& face=mesh.triangles[f];
        for (unsigned k=0;k<3;++k) {
            const auto a=face[k],b=face[(k+1)%3];
            if (a==b) continue;
            const auto found=boundary_index.find(key(a,b));
            if (found==boundary_index.end()) continue;
            const auto e=found->second;
            result.words[result.face_edges_offset+3*f+k]=e;
            incidences[e].push_back({f,a==result.boundary.edges[e].from ? 1U:0U});
        }
    }
    for (std::size_t e=0;e<incidences.size();++e) {
        if (result.words.size()+1+2*incidences[e].size()>UINT32_MAX)
            throw std::runtime_error("Robust edge incidence table exceeds 32 bits.");
        result.boundary.edges[e].padding=static_cast<std::uint32_t>(result.words.size());
        result.words.push_back(static_cast<std::uint32_t>(incidences[e].size()));
        for (const auto& use : incidences[e]) { result.words.push_back(use[0]); result.words.push_back(use[1]); }
    }
    result.wall_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    return result;
}
} // namespace winding
