#include "algorithms/paper_base/paper_base.hpp"
#include <cmath>
#include <cstring>
#include <iostream>
#include <numbers>
#include <random>
#include <stdexcept>
namespace {
using winding::Vec3; using winding::Mesh;
void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
void near(double actual,double expected,double tolerance=2e-5) {
    if (!std::isfinite(actual) || std::abs(actual-expected)>tolerance) throw std::runtime_error("Paper-base result disagrees with reference: "+std::to_string(actual)+" versus "+std::to_string(expected));
}
Vec3 sub(const Vec3& a,const Vec3& b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
Vec3 cross(const Vec3& a,const Vec3& b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
double dot(const Vec3& a,const Vec3& b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
double reference(const Mesh& mesh,const Vec3& input) {
    const auto q=winding::fp32_coordinates(input);
    double result=0;
    for (const auto& f : mesh.triangles) {
        const auto a=sub(winding::fp32_coordinates(mesh.vertices[f[0]]),q),b=sub(winding::fp32_coordinates(mesh.vertices[f[1]]),q),c=sub(winding::fp32_coordinates(mesh.vertices[f[2]]),q);
        const double la=std::sqrt(dot(a,a)),lb=std::sqrt(dot(b,b)),lc=std::sqrt(dot(c,c));
        result+=2*std::atan2(dot(a,cross(b,c)),la*lb*lc+dot(a,b)*lc+dot(b,c)*la+dot(c,a)*lb);
    }
    return result/(4*std::numbers::pi);
}
}
int main(int argc,char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=2) throw std::runtime_error("Pass paper-base shader path.");
        {
            winding::ContextOptions options; options.validation=true;
            winding::VulkanContext context(options,messages);
            Mesh triangle{{{1,0,0},{0,1,0},{0,0,1}},{{0,1,2}}};
            winding::PaperEvaluator evaluator(context,triangle,argv[1]);
            winding::PaperOptions computation; computation.direction={1,1,1}; computation.edge_batch=1; computation.query_batch=3;
            std::vector<Vec3> points{{0,0,0},{.125,.125,.125},{1,1,1},{-.5,-.5,-.5},{2,-1,.3}};
            auto result=evaluator.evaluate(points,computation);
            near(result.field.values[0],.125);
            require(evaluator.statistics().oriented_edges==3 && result.field.dispatches==6,"Boundary or tiled accumulation is incorrect.");
            for (std::size_t i=0;i<points.size();++i) near(result.field.values[i],reference(triangle,points[i]));
            computation.direction={-1,-1,-1};
            result=evaluator.evaluate(points,computation);
            for (std::size_t i=0;i<points.size();++i) near(result.field.values[i],reference(triangle,points[i]));
            std::swap(triangle.triangles[0][1],triangle.triangles[0][2]);
            winding::PaperEvaluator reversed(context,triangle,argv[1]);
            near(reversed.evaluate(points,computation).field.values[0],-.125);
            triangle.triangles.push_back(triangle.triangles.front());
            winding::PaperEvaluator weighted(context,triangle,argv[1]);
            near(weighted.evaluate(points,computation).field.values[0],-.25);
            Mesh tetra{{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{0,2,1},{0,1,3},{0,3,2},{1,2,3}}};
            points={{.125,.125,.125},{2,2,2},{-1,-1,-1},{.25,.25,.25}};
            computation.direction={.37,.53,.71};
            winding::PaperEvaluator closed(context,tetra,argv[1]);
            require(closed.statistics().oriented_edges==0,"Closed mesh unexpectedly has a boundary.");
            result=closed.evaluate(points,computation);
            near(result.field.values[0],1); near(result.field.values[1],0); near(result.field.values[2],0); near(result.field.values[3],1);
            Mesh unwelded;
            for (const auto& face : tetra.triangles) {
                const auto first=static_cast<std::uint32_t>(unwelded.vertices.size());
                for (auto vertex : face) unwelded.vertices.push_back(tetra.vertices[vertex]);
                unwelded.triangles.push_back({first,first+1,first+2});
            }
            winding::PaperEvaluator soup_tetra(context,unwelded,argv[1]);
            require(soup_tetra.statistics().oriented_edges==12,"Unwelded boundary connectivity was lost.");
            result=soup_tetra.evaluate(points,computation);
            for (std::size_t i=0;i<points.size();++i) near(result.field.values[i],reference(tetra,points[i]));
            tetra.triangles.pop_back();
            winding::PaperEvaluator open(context,tetra,argv[1]);
            result=open.evaluate(points,computation);
            for (std::size_t i=0;i<points.size();++i) near(result.field.values[i],reference(tetra,points[i]));
            // Exercise a partial workgroup and cone sums across many edge tiles
            // against an independent double atan2 oracle on effective inputs.
            std::mt19937_64 generator(94723);
            std::uniform_real_distribution<double> coordinate(-1,1);
            Mesh soup;
            for (unsigned i=0;i<19;++i) {
                const auto first=static_cast<std::uint32_t>(soup.vertices.size());
                for (unsigned j=0;j<3;++j) soup.vertices.push_back({coordinate(generator),coordinate(generator),coordinate(generator)});
                soup.triangles.push_back({first,first+1,first+2});
            }
            points.clear();
            for (unsigned i=0;i<65;++i) points.push_back({2*coordinate(generator),2*coordinate(generator),2*coordinate(generator)});
            winding::PaperEvaluator random_soup(context,soup,argv[1]);
            computation.query_batch=65; computation.edge_batch=7;
            result=random_soup.evaluate(points,computation);
            require(result.field.dispatches==9,"Random soup did not exercise a partial workgroup and tiled cone carry.");
            for (std::size_t i=0;i<points.size();++i) near(result.field.values[i],reference(soup,points[i]));
            // Default adaptive tiling (same rule as paper_robust/ray_retry): 1,500
            // queries and 600 boundary edges give 1,024-query batches and 256-edge
            // tiles, 2 x 3 = 6 dispatches. The per-query cone order and Kahan carry
            // are unchanged, so values and diagnostics must match a small tiling bit for bit.
            {
                Mesh many;
                for (unsigned i=0;i<200;++i) {
                    const auto first=static_cast<std::uint32_t>(many.vertices.size());
                    for (unsigned j=0;j<3;++j) many.vertices.push_back({coordinate(generator),coordinate(generator),coordinate(generator)});
                    many.triangles.push_back({first,first+1,first+2});
                }
                std::vector<Vec3> queries;
                for (unsigned i=0;i<1500;++i) queries.push_back({2*coordinate(generator),2*coordinate(generator),2*coordinate(generator)});
                winding::PaperEvaluator tiled(context,many,argv[1]);
                require(tiled.statistics().oriented_edges==600,"Soup boundary edge count changed.");
                winding::PaperOptions defaults; defaults.direction={.37,.53,.71};
                const auto adaptive=tiled.evaluate(queries,defaults);
                require(adaptive.field.dispatches==6,"Default paper-base tiling did not use 1,024-query batches with 256-edge tiles.");
                winding::PaperOptions small=defaults; small.query_batch=65; small.edge_batch=7;
                const auto legacy=tiled.evaluate(queries,small);
                require(legacy.field.dispatches==24*86,"Small paper-base tiling was miscounted.");
                require(std::memcmp(adaptive.diagnostics.data(),legacy.diagnostics.data(),queries.size()*sizeof(winding::PaperSample))==0,
                    "Default tiling changed paper-base values or diagnostics.");
                for (std::size_t i=0;i<queries.size();i+=50)
                    if (!adaptive.diagnostics[i].flags) near(adaptive.field.values[i],reference(many,queries[i]),1e-4);
            }
            // A bounded partial traversal must never look like a valid winding.
            computation.direction={1,1,1}; computation.candidate_limit=1;
            const std::vector<Vec3> origin{{0,0,0}};
            result=weighted.evaluate(origin,computation);
            require((result.diagnostics[0].flags&1) && std::isnan(result.field.values[0]),"Truncated crossing sum was not invalidated.");
            computation.candidate_limit=65536;
            computation.direction={1,0,0};
            result=evaluator.evaluate(origin,computation);
            require((result.diagnostics[0].flags&4) && std::isnan(result.field.values[0]),"Singular boundary cone was not reported.");
            computation.direction={0,0,0};
            bool rejected=false;
            try { (void)evaluator.evaluate(origin,computation); } catch (const std::runtime_error&) { rejected=true; }
            require(rejected,"Zero ray direction was accepted.");
            computation.direction={.37,.53,.71};
            unsigned pumps=0; computation.keep_going=[&] { return ++pumps<4; };
            bool cancelled=false;
            try { (void)open.evaluate(points,computation); } catch (const winding::BruteForceCancelled&) { cancelled=true; }
            require(cancelled,"Paper-base evaluation did not support cancellation.");
            computation.keep_going={};
            result=open.evaluate(points,computation);
            for (std::size_t i=0;i<points.size();++i) near(result.field.values[i],reference(tetra,points[i]));
        }
        require(!messages.errors.load() && !messages.warnings.load(),"Vulkan validation errors/warnings occurred.");
        std::cout<<"Paper-base analytic open/closed, reversed/weighted, unwelded/random soup, direction, tiling, guards, reuse, cancellation, and invalid-result checks passed.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
