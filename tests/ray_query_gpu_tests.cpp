#include "algorithms/ray_query/ray_scene.hpp"
#include "algorithms/brute_force/brute_force.hpp"
#include "vulkan/buffer.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>

namespace {
using winding::Mesh; using winding::Vec3; using winding::Ray;
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
void near(double actual, double expected) {
    if (!std::isfinite(actual) || std::abs(actual-expected)>3e-5*(1+std::abs(expected))) throw std::runtime_error("Ray distance or barycentrics disagree with reference.");
}
template<class Call> void rejects(Call call) {
    try { call(); } catch (const std::exception&) { return; }
    throw std::runtime_error("Invalid ray-query input was accepted.");
}
Vec3 sub(const Vec3& a, const Vec3& b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
Vec3 cross(const Vec3& a, const Vec3& b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
double dot(const Vec3& a, const Vec3& b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
struct Reference {
    std::uint32_t total=0, front=0, primitive=UINT32_MAX;
    double t=std::numeric_limits<double>::infinity(), u=0, v=0, minimum=1;
};
// Independent Moller-Trumbore calculation on promoted effective FP32 inputs.
// This oracle is test-only and is not a timed application method.
Reference reference(const Mesh& mesh, const Ray& ray) {
    Reference result;
    const auto origin = winding::fp32_coordinates(ray.origin), direction = winding::fp32_coordinates(ray.direction);
    for (std::size_t i=0;i<mesh.triangles.size();++i) {
        const auto& f = mesh.triangles[i];
        const auto a = winding::fp32_coordinates(mesh.vertices[f[0]]);
        const auto e1 = sub(winding::fp32_coordinates(mesh.vertices[f[1]]),a), e2 = sub(winding::fp32_coordinates(mesh.vertices[f[2]]),a);
        const auto p = cross(direction,e2);
        const double det = dot(e1,p);
        if (std::abs(det)<1e-12) continue;
        const auto s = sub(origin,a), q = cross(s,e1);
        const double u = dot(s,p)/det, v = dot(direction,q)/det, t = dot(e2,q)/det;
        if (u<0 || v<0 || u+v>1 || t<ray.t_min || t>ray.t_max) continue;
        ++result.total;
        if (dot(cross(e1,e2),direction)<0) ++result.front;
        result.minimum = std::min({result.minimum,u,v,1-u-v});
        if (t<result.t) { result.t=t; result.u=u; result.v=v; result.primitive=static_cast<std::uint32_t>(i); }
    }
    return result;
}
void compare(const winding::RayHit& hit, const Reference& expected) {
    require(!hit.flags && hit.intersections==expected.total && hit.front_faces==expected.front &&
            hit.back_faces==expected.total-expected.front,"All-hit counts or facing disagree with reference.");
    if (expected.total) {
        near(hit.nearest_t,expected.t); near(hit.nearest_u,expected.u); near(hit.nearest_v,expected.v);
        require(hit.nearest_primitive==expected.primitive,"Nearest primitive ID is incorrect.");
    } else require(hit.nearest_primitive==UINT32_MAX && std::isinf(hit.nearest_t) && std::isnan(hit.nearest_u),"Miss marker is incorrect.");
}
} // namespace

int main(int argc, char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=2) throw std::runtime_error("Pass the compiled ray-query shader.");
        const std::filesystem::path shader(argv[1]);
        {
            winding::ContextOptions options; options.validation=true;
            winding::VulkanContext context(options,messages);
            Mesh triangle{{{0,0,0},{2,0,0},{0,2,0}},{{0,1,2}}};
            std::vector<Ray> pattern{
                {{.5,.5,-1},{0,0,1}}, {{.5,.5,1},{0,0,-1}}, {{3,3,-1},{0,0,1}},
                {{.5,.5,-1},{0,0,2}}, {{.5,.5,-1},{0,0,1},1e-4f,.5f},
                {{.5,.5,-1},{1,0,0}}, {{.000001,.5,-1},{0,0,1}}};
            winding::RayScene scene(context,triangle);
            require(scene.tlas()!=VK_NULL_HANDLE && scene.statistics().triangles==1 && scene.statistics().storage_bytes>0,
                    "Acceleration structures were not constructed.");
            for (std::size_t count : {1U,63U,64U,65U,137U}) {
                std::vector<Ray> rays;
                for (std::size_t i=0;i<count;++i) rays.push_back(pattern[i%pattern.size()]);
                const auto result = scene.trace(rays,shader);
                require(result.hits.size()==count && result.dispatches==(count+63)/64,"Ray batching or tail count is incorrect.");
                for (std::size_t i=0;i<count;++i) compare(result.hits[i],reference(triangle,rays[i]));
            }
            auto result = scene.trace(pattern,shader);
            require(result.hits[6].near_edge==1,"Near-edge barycentrics were not reported.");
            winding::RayQueryOptions query_options; query_options.barycentric_epsilon=0;
            result = scene.trace(pattern,shader,query_options);
            require(result.hits[6].near_edge==0,"Barycentric warning threshold was ignored.");
            std::swap(triangle.triangles[0][1],triangle.triangles[0][2]);
            winding::RayScene reversed(context,triangle);
            result = reversed.trace(pattern,shader);
            for (std::size_t i=0;i<pattern.size();++i) compare(result.hits[i],reference(triangle,pattern[i]));

            Mesh stack;
            for (std::uint32_t i=0;i<8;++i) {
                stack.vertices.insert(stack.vertices.end(),{{0,0,double(i)},{2,0,double(i)},{0,2,double(i)}});
                stack.triangles.push_back({3*i,3*i+1,3*i+2});
            }
            winding::RayScene stacked(context,stack);
            const std::vector<Ray> forward{{{.5,.5,-1},{0,0,1}}};
            result = stacked.trace(forward,shader);
            compare(result.hits[0],reference(stack,forward[0]));
            require(result.hits[0].intersections==8,"Traversal stopped at an accepted closest hit.");
            query_options.candidate_limit=3;
            result = stacked.trace(forward,shader,query_options);
            require(result.hits[0].intersections==3 && result.hits[0].flags==1,"Candidate truncation was not explicit.");
            query_options.candidate_limit=8;
            result = stacked.trace(forward,shader,query_options);
            require(result.hits[0].intersections==8 && !result.hits[0].flags,"An exact candidate budget was falsely truncated.");
            Mesh tetra{{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{0,2,1},{0,1,3},{0,3,2},{1,2,3}}};
            const std::vector<Ray> tetra_rays{{{.125,.125,.125},{1,0,0}},{{-1,.125,.125},{1,0,0}},{{2,2,2},{1,0,0}}};
            winding::RayScene closed(context,tetra);
            result = closed.trace(tetra_rays,shader);
            for (std::size_t i=0;i<tetra_rays.size();++i) compare(result.hits[i],reference(tetra,tetra_rays[i]));
            require(result.hits[0].back_faces==1 && result.hits[0].front_faces==0 && result.hits[1].intersections==2,
                    "Closed-shell crossing orientation is incorrect.");
            Mesh unwelded;
            for (const auto& f : tetra.triangles) {
                const auto first=static_cast<std::uint32_t>(unwelded.vertices.size());
                for (auto i : f) unwelded.vertices.push_back(tetra.vertices[i]);
                unwelded.triangles.push_back({first,first+1,first+2});
            }
            winding::RayScene soup(context,unwelded);
            const auto soup_hits = soup.trace(tetra_rays,shader);
            for (std::size_t i=0;i<tetra_rays.size();++i) require(soup_hits.hits[i].intersections==result.hits[i].intersections,
                                                              "Unwelding changed interior intersection counts.");
            Mesh degenerate{{{0,0,0},{1,0,0},{2,0,0}},{{0,1,2}}};
            winding::RayScene collapsed(context,degenerate);
            require(!collapsed.trace(forward,shader).hits[0].intersections,"A degenerate triangle produced a hit.");

            std::mt19937 generator(8129);
            std::uniform_real_distribution<double> random(-3,3);
            Mesh random_mesh;
            for (std::uint32_t i=0;i<129;++i) {
                for (int j=0;j<3;++j) random_mesh.vertices.push_back({random(generator),random(generator),random(generator)});
                random_mesh.triangles.push_back({3*i,3*i+1,3*i+2});
            }
            std::vector<Ray> random_rays;
            std::vector<Reference> references;
            while (random_rays.size()<137) {
                Ray ray{{random(generator),random(generator),random(generator)},{random(generator),random(generator),random(generator)},1e-4f,100};
                const auto expected=reference(random_mesh,ray);
                // This fixture checks interior hits. Edge stress and correction
                // are a separate experiment; do not apply these fixture filters
                // to the final numerical-accuracy metrics.
                if (expected.total && expected.minimum<1e-3) continue;
                random_rays.push_back(ray); references.push_back(expected);
            }
            winding::RayScene random_scene(context,random_mesh);
            query_options = {}; query_options.query_batch=17;
            result = random_scene.trace(random_rays,shader,query_options);
            require(result.dispatches==9,"Partial ray batches were omitted.");
            for (std::size_t i=0;i<random_rays.size();++i) compare(result.hits[i],references[i]);
            query_options.candidate_limit=0;
            rejects([&] { (void)scene.trace(pattern,shader,query_options); });
            query_options={}; query_options.barycentric_epsilon=std::numeric_limits<float>::quiet_NaN();
            rejects([&] { (void)scene.trace(pattern,shader,query_options); });
            auto invalid=pattern; invalid[0].direction={0,0,0};
            rejects([&] { (void)scene.trace(invalid,shader); });
            invalid=pattern; invalid[0].t_max=invalid[0].t_min;
            rejects([&] { (void)scene.trace(invalid,shader); });
            triangle.triangles[0][0]=99;
            rejects([&] { winding::RayScene invalid_scene(context,triangle); });
            rejects([&] { winding::RayScene invalid_scene(context,{}); });
            winding::Buffer ordinary(context,16,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            rejects([&] { (void)ordinary.device_address(); });
        }
        require(!messages.errors.load() && !messages.warnings.load(),"Vulkan validation reported errors/warnings.");
        std::cout << "Ray scene, all-hit traversal, facing, intervals, barycentrics, guards, reuse, budget, random-reference, and rejection checks passed; zero validation errors/warnings.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
