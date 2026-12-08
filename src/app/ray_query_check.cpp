#include "app/ray_query_check.hpp"
#include "algorithms/ray_query/ray_scene.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <ostream>

namespace winding {
void run_ray_query_check(const VulkanContext& context, const std::filesystem::path& shader,
                         const Mesh* supplied_mesh, const TestCase* testcase, std::ostream& output) {
    Mesh fixture;
    std::vector<Ray> rays;
    if (!supplied_mesh) {
        for (std::uint32_t i=0;i<8;++i) {
            fixture.vertices.insert(fixture.vertices.end(),{{0,0,double(i)},{2,0,double(i)},{0,2,double(i)}});
            fixture.triangles.push_back({3*i,3*i+1,3*i+2});
        }
        const std::array<Ray,7> pattern{{
            {{.5,.5,-1},{0,0,1},1e-4f,100}, {{.5,.5,9},{0,0,-1},1e-4f,100},
            {{3,3,-1},{0,0,1},1e-4f,100}, {{.5,.5,-1},{0,0,1},1e-4f,.5f},
            {{.5,.5,-1},{0,0,1},2.5f,5.5f}, {{.5,.5,-1},{0,0,1},1e-4f,1.5f},
            {{.5,.5,3.5},{0,0,1},1e-4f,100}}};
        for (std::size_t i=0;i<137;++i) rays.push_back(pattern[i%pattern.size()]);
        supplied_mesh = &fixture;
        output << "\nRay-query self-check: eight parallel triangles, 137 analytic rays.\n";
    } else {
        if (!testcase) throw std::runtime_error("Case ray diagnostics require a slice and direction.");
        if (supplied_mesh->vertices.empty() || supplied_mesh->triangles.empty()) throw std::runtime_error("Case ray diagnostics require a nonempty triangle mesh.");
        auto slice = testcase->slice; slice.resolution = {8,4};
        Vec3 minimum = supplied_mesh->vertices.front(), maximum = minimum;
        for (const auto& p : supplied_mesh->vertices) for (std::size_t i=0;i<3;++i) {
            minimum[i] = std::min(minimum[i],p[i]); maximum[i] = std::max(maximum[i],p[i]);
        }
        Vec3 center{}; for (std::size_t i=0;i<3;++i) center[i] = minimum[i]+(maximum[i]-minimum[i])*.5;
        const double radius = .5*std::hypot(maximum[0]-minimum[0],maximum[1]-minimum[1],maximum[2]-minimum[2]);
        const auto& d = testcase->ray_direction;
        const double length = std::hypot(d[0],d[1],d[2]);
        for (std::uint32_t row=0;row<4;++row) for (std::uint32_t column=0;column<8;++column) {
            const auto q = slice_point(slice,column,row);
            const double reach = (std::hypot(q[0]-center[0],q[1]-center[1],q[2]-center[2])+radius+std::max(1.0,radius*.01))/length;
            if (!std::isfinite(reach) || reach>std::numeric_limits<float>::max()) throw std::runtime_error("Diagnostic ray range exceeds FP32.");
            rays.push_back({q,d,1e-4f,static_cast<float>(reach)});
        }
        output << "\nCase ray diagnostic: 32 slice points (8 x 4, original extent) along the manifest ray direction.\n";
    }
    RayScene scene(context,*supplied_mesh);
    const auto result = scene.trace(rays,shader);
    const auto& s = scene.statistics();
    output << std::setprecision(8) << "BLAS: " << s.vertices << " vertices, " << s.triangles << " triangles; TLAS: one identity instance"
           << "\nGPU geometry upload: " << s.upload_ms << " ms; BLAS build: " << s.blas_ms << " ms; TLAS build: " << s.tlas_ms << " ms"
           << "\nScene build wall time: " << s.wall_ms << " ms"
           << "\nRequested AS storage: " << s.storage_bytes << " bytes; scratch allocation: " << s.scratch_bytes
           << " bytes; retained vertex/index buffers: " << s.geometry_bytes
           << " bytes; total temporary buffers: " << s.temporary_bytes << " bytes"
           << "\nTrace: " << rays.size() << " rays, " << result.dispatches << " dispatches"
           << "\nGPU ray upload/initialization: " << result.upload_ms << " ms; traversal: " << result.compute_ms << " ms; download: " << result.download_ms << " ms"
           << "\nTrace job wall time: " << result.wall_ms << " ms\n";
    std::uint64_t total=0, front=0, back=0, edge=0, truncated=0;
    for (std::size_t i=0;i<result.hits.size();++i) {
        const auto& h = result.hits[i];
        total += h.intersections; front += h.front_faces; back += h.back_faces; edge += h.near_edge;
        if (h.flags) ++truncated;
        if (!testcase) {
            constexpr std::uint32_t expected_count[]{8,8,0,0,3,1,4}, expected_front[]{0,8,0,0,0,0,0};
            constexpr float expected_t[]{1,2,0,0,3,1,.5f};
            const auto j = i%7;
            if (h.intersections!=expected_count[j] || h.front_faces!=expected_front[j] || h.flags || h.near_edge ||
                (h.intersections && (std::abs(h.nearest_t-expected_t[j])>1e-5f || std::abs(h.nearest_u-.25f)>1e-5f || std::abs(h.nearest_v-.25f)>1e-5f)))
                throw std::runtime_error("Ray-query analytic fixture disagrees with the GPU result.");
        }
        if (i<8) {
            output << "Ray " << i << ": " << h.intersections << " hits (front " << h.front_faces << ", back " << h.back_faces << "), near-edge " << h.near_edge;
            if (h.intersections) output << ", nearest t " << h.nearest_t << ", primitive " << h.nearest_primitive;
            output << '\n';
        }
    }
    output << "Total candidates: " << total << "; front: " << front << "; back: " << back << "; near-edge candidates: " << edge
           << "; flagged rays: " << truncated << '\n';
    if (truncated) throw std::runtime_error("Ray traversal returned partial or unexpected candidate data.");
    if (!testcase) output << "Ray-query self-check PASSED: analytic counts, facing, intervals, and barycentrics match; output guards intact.\n";
    else output << "Raw case traversal completed; counters and guards checked. Counts have not been certified against a case-specific intersection reference.\n";
    output << "This checkpoint reports intersections only. No paper winding number, robustness correction, or ray retry has run.\n";
}
} // namespace winding
