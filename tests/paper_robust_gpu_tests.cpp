#include "algorithms/paper_robust/paper_robust.hpp"
#include "app/testcase.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
using winding::Mesh; using winding::Vec3;
void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
void near(double value,double expected,double tolerance=2e-5) {
    if (!std::isfinite(value) || std::abs(value-expected)>tolerance)
        throw std::runtime_error("Robust winding mismatch: "+std::to_string(value)+" versus "+std::to_string(expected));
}
Vec3 sub(const Vec3& a,const Vec3& b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
Vec3 cross(const Vec3& a,const Vec3& b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
double dot(const Vec3& a,const Vec3& b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
double reference(const Mesh& mesh,const Vec3& input) {
    const auto q=winding::fp32_coordinates(input); double sum=0;
    for (const auto& f : mesh.triangles) {
        const auto a=sub(winding::fp32_coordinates(mesh.vertices[f[0]]),q),b=sub(winding::fp32_coordinates(mesh.vertices[f[1]]),q),c=sub(winding::fp32_coordinates(mesh.vertices[f[2]]),q);
        const double la=std::sqrt(dot(a,a)),lb=std::sqrt(dot(b,b)),lc=std::sqrt(dot(c,c));
        sum+=2*std::atan2(dot(a,cross(b,c)),la*lb*lc+dot(a,b)*lc+dot(b,c)*la+dot(c,a)*lb);
    }
    return sum/(4*std::numbers::pi);
}
void finite_valid(const winding::RobustResult& r) {
    for (const auto& s : r.diagnostics) require(std::isfinite(s.value) && !(s.flags&256),"Unexpected invalid robust result.");
}
}
int main(int argc,char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=3) throw std::runtime_error("Pass robust shader path and repository root.");
        {
            winding::ContextOptions setup; setup.validation=true;
            winding::VulkanContext context(setup,messages);
            const std::filesystem::path shader(argv[1]),root(argv[2]);
            Mesh triangle{{{1,0,0},{0,1,0},{0,0,1}},{{0,1,2}}};
            winding::PaperRobustEvaluator open(context,triangle,shader);
            winding::RobustOptions options; options.edge_batch=1; options.query_batch=3;
            std::vector<Vec3> points{{0,0,0},{.125,.125,.125},{2,-1,.3},{-.5,-.5,-.5},{1,1,1}};
            auto r=open.evaluate(points,options); finite_valid(r);
            for (std::size_t i=0;i<points.size();++i) near(r.field.values[i],reference(triangle,points[i]));
            require((r.diagnostics[0].flags&32) && (r.diagnostics[0].flags&1024) && !(r.diagnostics[0].flags&64),
                    "Open vertex singularity did not use a local patch with cone-chain cancellation.");
            std::cout<<"Open vertex correction: value "<<r.field.values[0]<<", flags "<<r.diagnostics[0].flags<<".\n";
            options.direction={1,1,0}; r=open.evaluate(points,options); finite_valid(r);
            for (std::size_t i=0;i<points.size();++i) near(r.field.values[i],reference(triangle,points[i]));
            options.direction={-1,-1,0}; r=open.evaluate(points,options); finite_valid(r);
            for (std::size_t i=0;i<points.size();++i) near(r.field.values[i],reference(triangle,points[i]));
            triangle.triangles={{0,1,2},{0,1,2},{0,2,1}};
            winding::PaperRobustEvaluator nonmanifold(context,triangle,shader);
            options.direction={1,0,0}; r=nonmanifold.evaluate(points,options); finite_valid(r);
            for (std::size_t i=0;i<points.size();++i) near(r.field.values[i],reference(triangle,points[i]));
            require((r.diagnostics[0].flags&1024) && !(r.diagnostics[0].flags&64),"Signed non-manifold boundary did not cancel locally.");

            Mesh tetra{{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{0,2,1},{0,1,3},{0,3,2},{1,2,3}}};
            winding::PaperRobustEvaluator closed(context,tetra,shader);
            points={{.125,.125,.125}}; options.direction={.875,-.125,-.125};
            r=closed.evaluate(points,options); near(r.field.values[0],1);
            require((r.diagnostics[0].flags&32) && !(r.diagnostics[0].flags&64),"Closed vertex did not use local correction.");
            near(r.diagnostics[0].auxiliary_winding,1,1e-4);
            options.direction={.375,.375,-.125}; r=closed.evaluate(points,options); near(r.field.values[0],1);
            require((r.diagnostics[0].flags&32) && !(r.diagnostics[0].flags&64),"Shared edge did not use local correction.");
            options.patch_capacity=1; r=closed.evaluate(points,options); near(r.field.values[0],1);
            require((r.diagnostics[0].flags&128) && (r.diagnostics[0].flags&64) && r.diagnostics[0].fallback_faces==4,
                    "Patch overflow did not use a complete GPU direct fallback.");
            options.patch_capacity=64;
            // A reported t=0 face-interior hit must not be certified as an
            // off-surface answer. Omitted hits require the later distance filter.
            points={{.25,.25,0}}; options.direction={0,0,1}; r=closed.evaluate(points,options);
            std::cout<<"Surface diagnostic: value "<<r.field.values[0]<<", flags "<<r.diagnostics[0].flags
                     <<", nearest t "<<r.diagnostics[0].nearest_t<<", fallback faces "<<r.diagnostics[0].fallback_faces<<".\n";
            require(std::isnan(r.field.values[0]) && (r.diagnostics[0].flags&256) && (r.diagnostics[0].flags&64),
                    "A true surface query was concealed as a valid result.");

            tetra.triangles.insert(tetra.triangles.end(),{{0,2,1},{0,1,3},{0,3,2},{1,2,3}});
            winding::PaperRobustEvaluator doubled(context,tetra,shader);
            points={{.125,.125,.125}}; options.direction={.875,-.125,-.125};
            r=doubled.evaluate(points,options); near(r.field.values[0],2);
            require((r.diagnostics[0].flags&32) && !(r.diagnostics[0].flags&64),"Repeated closed sheets did not use local correction.");
            near(r.diagnostics[0].auxiliary_winding,2,1e-4);
            points={{.125,.125,.125}}; options.direction={.37,.53,.71}; options.candidate_limit=1;
            r=doubled.evaluate(points,options); near(r.field.values[0],2);
            require((r.diagnostics[0].flags&1) && (r.diagnostics[0].flags&64),"Truncated ray was not recomputed directly.");
            options.candidate_limit=65536;
            points.assign(65,Vec3{.125,.125,.125}); r=doubled.evaluate(points,options); finite_valid(r);
            for (double value : r.field.values) near(value,2);
            unsigned pumps=0; options.keep_going=[&] { return ++pumps<5; };
            bool cancelled=false;
            try { (void)doubled.evaluate(points,options); } catch (const winding::BruteForceCancelled&) { cancelled=true; }
            require(cancelled,"Robust cancellation did not interrupt between completed submissions.");
            options.keep_going={}; r=doubled.evaluate(points,options); finite_valid(r);
            for (double value : r.field.values) near(value,2);

            const auto testcase=winding::load_case(root/"testcases/03-high-boundary/case.json");
            const auto mesh=winding::load_obj(testcase.mesh_path);
            const auto expected=winding::load_expected_samples(*testcase.expected_samples_path);
            winding::PaperRobustEvaluator unwelded(context,mesh,shader);
            require(unwelded.statistics().oriented_edges==57600,"The unwelded boundary was modified.");
            points.clear(); for (const auto& sample : expected) points.push_back(sample.position);
            options.direction=testcase.ray_direction; options.edge_batch=1024; options.query_batch=64;
            r=unwelded.evaluate(points,options); finite_valid(r);
            for (std::size_t i=0;i<points.size();++i) near(r.field.values[i],expected[i].winding);
            near(r.field.values[0],reference(mesh,points[0]));
            require((r.diagnostics[0].flags&32) && (r.diagnostics[0].flags&1024) && !(r.diagnostics[0].flags&64),
                    "The original NaN query was not fixed by local cone-chain cancellation.");
            std::cout<<"Unwelded original NaN: "<<r.field.values[0]<<", selected faces "<<r.diagnostics[0].patch_faces
                     <<", flags "<<r.diagnostics[0].flags<<"; all "<<points.size()<<" samples passed.\n";

            const auto aligned=winding::load_case(root/"testcases/02-edge-vertex/case.json");
            const auto aligned_mesh=winding::load_obj(aligned.mesh_path);
            winding::PaperRobustEvaluator edge_mesh(context,aligned_mesh,shader);
            auto slice=aligned.slice; slice.resolution={32,18}; points.clear();
            for (unsigned j=0;j<18;++j) for (unsigned i=0;i<32;++i) points.push_back(winding::fp32_coordinates(winding::slice_point(slice,i,j)));
            options.direction=aligned.ray_direction;
            r=edge_mesh.evaluate(points,options); finite_valid(r);
            unsigned corrected=0;
            for (std::size_t i=0;i<points.size();++i) {
                const auto& q=points[i]; near(r.field.values[i],std::abs(q[0])+std::abs(q[1])+std::abs(q[2])<2?1:0);
                if (r.diagnostics[i].flags&32) ++corrected;
            }
            require(corrected>0,"Aligned octahedron slice did not exercise the correction.");
            std::cout<<"Aligned octahedron: "<<corrected<<" local corrections; all 576 analytic samples passed.\n";
        }
        require(messages.errors.load()==0 && messages.warnings.load()==0,"Vulkan validation errors/warnings occurred.");
        std::cout<<"Robust analytic/local correction, singular cancellation, fallback/overflow, surface, guards, cancellation/reuse, and case checks passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
