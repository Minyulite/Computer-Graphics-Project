#include "algorithms/surface_distance/surface_distance.hpp"
#include <cmath>
#include <iostream>
#include <limits>

namespace {
void require(bool condition,const char* message) { if (!condition) throw std::runtime_error(message); }
void near(double value,double expected) {
    require(std::abs(value-expected)<=2e-12*std::abs(expected)+1e-300,"GPU distance disagrees with analytic distance.");
}
}
int main(int argc,char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=2) throw std::runtime_error("Pass distance shader path.");
        {
            winding::VulkanContext context({},messages);
            using winding::Mesh; using winding::Vec3;
            Mesh triangle{{{0,0,0},{2,0,0},{0,2,0}},{{0,1,2}}};
            std::vector<Vec3> points{{.5,.5,1},{1,1,0},{1.5,1.5,0},{-1,-1,0},{3,0,0},{0,3,0},
                {.5,-.5,0},{-.5,.5,0},{.5,.5,.125},
                {.5,.5,std::nextafter(.125f,0.f)},{.5,.5,std::nextafter(.125f,1.f)},{2,2,0}};
            std::vector<double> expected{1,0,std::sqrt(.5),std::sqrt(2.),1,1,.5,.5,.125,points[9][2],points[10][2],std::sqrt(2.)};
            winding::DistanceOptions options; options.exclusion_distance=.125; options.query_batch=3; options.face_batch=1;
            auto check=[&](const Mesh& mesh,const std::vector<Vec3>& queries,const std::vector<double>& reference) {
                const auto r=winding::surface_distances(context,mesh,queries,argv[1],options);
                require(r.samples.size()==queries.size(),"Distance output count changed.");
                for (std::size_t i=0;i<queries.size();++i) {
                    near(r.samples[i].distance,reference[i]);
                    require(r.samples[i].excluded==std::uint32_t(reference[i]<=options.exclusion_distance),"Inclusive exclusion boundary is incorrect.");
                }
                return r;
            };
            check(triangle,points,expected);
            std::swap(triangle.triangles[0][1],triangle.triangles[0][2]); check(triangle,points,expected);
            Mesh tiled{{{0,0,20},{2,0,20},{0,2,20},{0,0,0},{2,0,0},{0,2,0},{0,0,-20},{2,0,-20},{0,2,-20}},
                {{0,1,2},{3,4,5},{6,7,8}}};
            points.assign(65,Vec3{.5,.5,1}); expected.assign(65,1);
            const auto r=check(tiled,points,expected);
            require(r.dispatches==66,"Partial query/face tiling did not execute the intended passes.");
            Mesh line{{{0,0,0},{1,0,0},{2,0,0}},{{0,1,2}}};
            check(line,{{1,.75,0},{3,0,0}}, {.75,1});
            Mesh point{{{0,0,0}},{{0,0,0}}}; check(point,{{1,2,2},{0,0,0}}, {3,0});
            for (double scale:{1e-20,1e20}) {
                Mesh scaled{{{0,0,0},{2*scale,0,0},{0,2*scale,0}},{{0,1,2}}};
                Vec3 q{.5*scale,.5*scale,scale}; const double z=winding::fp32_coordinates(q)[2];
                check(scaled,{q},{std::abs(z)});
            }
            // Oblique plane x+y+z=0, q=(t,t,t): perpendicular foot is the
            // origin, strictly inside this triangle; no closest-point oracle.
            Mesh oblique{{{2,-1,-1},{-1,2,-1},{-1,-1,2}},{{0,1,2}}};
            check(oblique,{{.5,.5,.5},{-.5,-.5,-.5},{0,0,0}}, {std::sqrt(.75),std::sqrt(.75),0});
            unsigned pumps=0; options.keep_going=[&] { return ++pumps<4; };
            bool cancelled=false;
            try { (void)winding::surface_distances(context,tiled,points,argv[1],options); }
            catch (const winding::BruteForceCancelled&) { cancelled=true; }
            require(cancelled,"Surface-distance cancellation failed after submissions.");
            options.keep_going={}; check(tiled,points,expected);
            options.exclusion_distance=-1;
            bool rejected=false;
            try { (void)winding::surface_distances(context,triangle,points,argv[1],options); }
            catch (const std::runtime_error&) { rejected=true; }
            require(rejected,"Negative exclusion distance accepted.");
        }
        require(messages.errors.load()==0 && messages.warnings.load()==0,"Vulkan distance validation messages occurred.");
        std::cout<<"Analytic face/edge/vertex/oblique distances, degenerate faces, FP32 scales, inclusive mask, tiling/guards and cancellation passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
