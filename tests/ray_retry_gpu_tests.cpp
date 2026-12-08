#include "algorithms/ray_retry/ray_retry.hpp"
#include "app/testcase.hpp"
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
using winding::Mesh; using winding::Vec3;
void require(bool condition,const char* message) { if (!condition) throw std::runtime_error(message); }
void near(double value,double expected,double tolerance=2e-5) {
    if (!std::isfinite(value) || !std::isfinite(expected) || std::abs(value-expected)>tolerance)
        throw std::runtime_error("Retry winding mismatch: "+std::to_string(value)+" versus "+std::to_string(expected));
}
Vec3 sub(const Vec3& a,const Vec3& b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
Vec3 cross(const Vec3& a,const Vec3& b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
double dot(const Vec3& a,const Vec3& b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
// Independent surface oracle on the same effective inputs, without rays/cones.
double reference(const Mesh& mesh,const Vec3& input) {
    const auto q=winding::fp32_coordinates(input); double sum=0;
    for (const auto& f : mesh.triangles) {
        const auto a=sub(winding::fp32_coordinates(mesh.vertices[f[0]]),q),b=sub(winding::fp32_coordinates(mesh.vertices[f[1]]),q),c=sub(winding::fp32_coordinates(mesh.vertices[f[2]]),q);
        const auto la=std::sqrt(dot(a,a)),lb=std::sqrt(dot(b,b)),lc=std::sqrt(dot(c,c));
        sum+=2*std::atan2(dot(a,cross(b,c)),la*lb*lc+dot(a,b)*lc+dot(b,c)*la+dot(c,a)*lb);
    }
    return sum/(4*std::numbers::pi);
}
void valid(const winding::RetryResult& r) {
    for (const auto& sample : r.diagnostics)
        require(std::isfinite(sample.value) && !(sample.flags&256),"Unexpected non-finite retry result.");
}
template<class F> void rejects(F call) {
    bool failed=false;
    try { call(); } catch (const std::runtime_error&) { failed=true; }
    require(failed,"Invalid retry configuration was accepted.");
}
}
int main(int argc,char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=3) throw std::runtime_error("Pass retry shader path and repository root.");
        {
            winding::ContextOptions setup; setup.validation=true;
            winding::VulkanContext context(setup,messages);
            const std::filesystem::path shader(argv[1]),root(argv[2]);
            const std::vector<Vec3> origin{{0,0,0}};
            Mesh quad{{{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}},{{0,1,2},{0,2,3}}};
            winding::RayRetryEvaluator square(context,quad,shader);
            winding::RetryOptions options; options.direction={0,0,1}; options.max_retries=1;
            options.directions={{2,.37,1}}; options.edge_batch=1; options.query_batch=3;
            auto r=square.evaluate(origin,options); valid(r); near(r.field.values[0],1./6);
            require(r.diagnostics[0].primary_flags&8,"Square fixture did not hit the internal edge.");
            require(r.diagnostics[0].direction_index==1 && r.diagnostics[0].attempts==2 &&
                    (r.diagnostics[0].flags&32) && !(r.diagnostics[0].flags&64),"A successful retry was not recorded correctly.");
            require(r.diagnostics[0].back_hits+r.diagnostics[0].front_hits==0,"Changed ray should miss the square.");
            near(r.diagnostics[0].cone_sum/(4*std::numbers::pi),-1./6);
            std::cout<<"Changed-ray open square: winding "<<r.field.values[0]<<", new cone winding "
                     <<r.diagnostics[0].cone_sum/(4*std::numbers::pi)<<", accepted direction 1.\n";
            options.directions={{-2,-.37,-1}}; r=square.evaluate(origin,options); near(r.field.values[0],1./6);

            Mesh triangle{{{1,0,0},{0,1,0},{0,0,1}},{{0,1,2}}};
            winding::RayRetryEvaluator open(context,triangle,shader);
            options=winding::RetryOptions{};
            r=open.evaluate(origin,options); near(r.field.values[0],.125);
            require((r.diagnostics[0].primary_flags&(4|8)) && r.diagnostics[0].direction_index==1 && !(r.diagnostics[0].flags&64),
                    "Open singularity was not repaired by a new direction.");
            options.max_retries=0; options.directions.clear(); r=open.evaluate(origin,options); near(r.field.values[0],.125);
            require(r.diagnostics[0].attempts==1 && (r.diagnostics[0].flags&128) && (r.diagnostics[0].flags&64) &&
                    r.diagnostics[0].direction_index==UINT32_MAX && r.diagnostics[0].fallback_faces==1,
                    "Zero retry budget did not perform a complete direct fallback.");
            options.max_retries=2; options.directions={{1,0,0},{1,0,0}};
            r=open.evaluate(origin,options); near(r.field.values[0],.125);
            require(r.diagnostics[0].attempts==3 && (r.diagnostics[0].flags&128) && (r.diagnostics[0].flags&64),
                    "Repeated bad directions did not exhaust the bounded schedule.");
            options.max_retries=8; options.directions.assign(8,Vec3{1,0,0});
            r=open.evaluate(origin,options); near(r.field.values[0],.125);
            require(r.diagnostics[0].attempts==9 && (r.diagnostics[0].flags&128) && (r.diagnostics[0].flags&64),
                    "Maximum supported retry budget did not terminate with fallback.");
            options.max_retries=1;
            r=open.evaluate(origin,options); near(r.field.values[0],.125);
            require(r.diagnostics[0].attempts==2,"The shader used a direction beyond the configured prefix.");
            options.max_retries=2; options.directions={{0,0,0}};
            rejects([&] { (void)open.evaluate(origin,options); });
            options.max_retries=1; rejects([&] { (void)open.evaluate(origin,options); });
            options=winding::RetryOptions{}; options.max_retries=9; rejects([&] { (void)open.evaluate(origin,options); });
            options=winding::RetryOptions{};
            triangle.triangles={{0,1,2},{0,1,2},{0,2,1}};
            winding::RayRetryEvaluator nonmanifold(context,triangle,shader);
            std::vector<Vec3> points{{0,0,0},{.125,.125,.125},{-.5,-.5,-.5},{1,1,1},{2,-1,.3}};
            r=nonmanifold.evaluate(points,options); valid(r);
            for (std::size_t i=0;i<points.size();++i) near(r.field.values[i],reference(triangle,points[i]));

            Mesh tetra{{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{0,2,1},{0,1,3},{0,3,2},{1,2,3}}};
            winding::RayRetryEvaluator closed(context,tetra,shader);
            points={{.125,.125,.125},{2,2,2},{-1,-1,-1}}; options.direction={.37,.53,.71};
            r=closed.evaluate(points,options); valid(r);
            for (std::size_t i=0;i<points.size();++i) {
                near(r.field.values[i],reference(tetra,points[i]));
                require(r.diagnostics[i].attempts==1 && r.diagnostics[i].direction_index==0,"Clean primary rays were traced again.");
            }
            options.direction={.875,-.125,-.125}; points={{.125,.125,.125}};
            r=closed.evaluate(points,options); near(r.field.values[0],1);
            require(r.diagnostics[0].attempts>1 && !(r.diagnostics[0].flags&64),"Closed vertex did not retry successfully.");
            options.direction={0,0,1}; points={{.25,.25,0}};
            r=closed.evaluate(points,options);
            require(std::isnan(r.field.values[0]) && (r.diagnostics[0].flags&16) && (r.diagnostics[0].flags&64) &&
                    (r.diagnostics[0].flags&256) && r.diagnostics[0].attempts==1,"Detected surface query was retried or concealed.");
            options.proximity_epsilon=.1f; points={{.25,.25,.01}};
            r=closed.evaluate(points,options); near(r.field.values[0],1);
            require((r.diagnostics[0].flags&16) && (r.diagnostics[0].flags&64) && r.diagnostics[0].attempts==1,
                    "Finite proximity query did not use immediate direct fallback.");
            tetra.triangles.insert(tetra.triangles.end(),{{0,2,1},{0,1,3},{0,3,2},{1,2,3}});
            winding::RayRetryEvaluator doubled(context,tetra,shader);
            options=winding::RetryOptions{}; options.direction={.37,.53,.71}; options.candidate_limit=1;
            points={{.125,.125,.125}}; r=doubled.evaluate(points,options); near(r.field.values[0],2);
            require((r.diagnostics[0].flags&1) && (r.diagnostics[0].flags&64) && r.diagnostics[0].attempts==1,
                    "Incomplete traversal did not request immediate full fallback.");

            options=winding::RetryOptions{}; options.direction={0,0,1}; options.max_retries=1; options.directions={{2,.37,1}};
            options.edge_batch=1; options.query_batch=64;
            points.assign(65,Vec3{0,0,0}); r=square.evaluate(points,options); valid(r);
            for (const auto& sample : r.diagnostics) { near(sample.value,1./6); require(sample.attempts==2,"Partial-batch retry counters are wrong."); }
            unsigned pumps=0; options.keep_going=[&] { return ++pumps<5; };
            bool cancelled=false;
            try { (void)square.evaluate(points,options); } catch (const winding::BruteForceCancelled&) { cancelled=true; }
            require(cancelled,"Retry cancellation did not stop between completed submissions.");
            options.keep_going={}; r=square.evaluate(points,options); valid(r);
            for (double value : r.field.values) near(value,1./6);

            const auto soup_case=winding::load_case(root/"testcases/03-high-boundary/case.json");
            const auto soup=winding::load_obj(soup_case.mesh_path);
            winding::RayRetryEvaluator unwelded(context,soup,shader);
            require(unwelded.statistics().oriented_edges==57600,"Retry variant changed the boundary workload.");
            const auto expected=winding::load_expected_samples(*soup_case.expected_samples_path);
            points.clear(); for (const auto& sample : expected) points.push_back(sample.position);
            options=winding::RetryOptions{}; options.direction=soup_case.ray_direction;
            options.directions=soup_case.retry->directions; options.max_retries=soup_case.retry->max_retries;
            r=unwelded.evaluate(points,options); valid(r);
            for (std::size_t i=0;i<points.size();++i) near(r.field.values[i],expected[i].winding);
            require(r.diagnostics[0].attempts>1 && !(r.diagnostics[0].flags&64),"Original unwelded singularity did not retry successfully.");
            std::cout<<"Original unwelded singularity: value "<<r.field.values[0]<<", attempts "<<r.diagnostics[0].attempts
                     <<", accepted direction "<<r.diagnostics[0].direction_index<<"; all 240 samples passed.\n";

            const auto aligned=winding::load_case(root/"testcases/02-edge-vertex/case.json");
            winding::RayRetryEvaluator edge_mesh(context,winding::load_obj(aligned.mesh_path),shader);
            auto slice=aligned.slice; slice.resolution={32,18}; points.clear();
            for (unsigned j=0;j<18;++j) for (unsigned i=0;i<32;++i) points.push_back(winding::fp32_coordinates(winding::slice_point(slice,i,j)));
            options.direction=aligned.ray_direction; options.directions=aligned.retry->directions; options.max_retries=aligned.retry->max_retries;
            r=edge_mesh.evaluate(points,options); valid(r);
            unsigned retried=0;
            for (std::size_t i=0;i<points.size();++i) {
                const auto& q=points[i]; near(r.field.values[i],std::abs(q[0])+std::abs(q[1])+std::abs(q[2])<2?1:0);
                if (r.diagnostics[i].attempts>1) ++retried;
                require(!(r.diagnostics[i].flags&64),"Aligned analytic case unexpectedly fell back.");
            }
            require(retried>0,"Aligned slice did not exercise retries.");
            std::cout<<"Aligned octahedron: "<<retried<<" queries retried; 576/576 analytic samples passed without fallback.\n";
        }
        require(messages.errors.load()==0 && messages.warnings.load()==0,"Vulkan validation errors/warnings occurred.");
        std::cout<<"Retry cone recomputation, bounded schedules, fallback/proximity/overflow, counters/guards, cancellation/reuse and case checks passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
