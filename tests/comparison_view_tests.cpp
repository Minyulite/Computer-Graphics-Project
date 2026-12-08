#include "visualization/comparison_view.hpp"
#include "visualization/heatmap_window.hpp"
#include <cmath>
#include <iostream>
#include <limits>

namespace {
void require(bool condition,const char* message) { if (!condition) throw std::runtime_error(message); }
void near(double a,double b) { require(std::abs(a-b)<3e-7,"Comparison geometry or camera mismatch."); }
template<class Call> void rejects(Call call) {
    bool rejected=false; try { call(); } catch (const std::exception&) { rejected=true; }
    require(rejected,"Invalid comparison metadata was accepted.");
}
double dot(const winding::ViewFloat4& a,const winding::ViewFloat4& b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
}
int main() {
    try {
        using namespace winding;
        Mesh mesh{{{-2,0,0},{2,0,0},{0,-2,0},{0,2,0},{0,0,-2},{0,0,2}},{{0,2,4}}};
        Slice slice{{0,0,1},{1,0,0},{0,1,0},{7.5,4.2},{2,2}};
        const auto geometry=comparison_geometry(mesh,slice); near(geometry->world_scale,std::sqrt(12.));
        near(geometry->slice.origin[2],1/std::sqrt(12.)); require(mesh.vertices[0][0]==-2,"Display normalization modified numerical mesh.");
        OrbitCamera camera;
        auto p=comparison_parameters(*geometry,camera,1280,800,{1,2},1e-4f,1.2);
        near(p.plane_origin[2],2.2/std::sqrt(12.)); near(p.plane_u[3],7.5/(2*std::sqrt(12.)));
        near(dot(p.forward,p.forward),1); near(dot(p.right,p.right),1); near(dot(p.up,p.up),1);
        near(dot(p.forward,p.right),0); near(dot(p.forward,p.up),0); near(dot(p.up,p.right),0);
        near(dot(p.eye,p.forward),-camera.distance);
        camera.orbit(80,10000); near(camera.pitch,1.45); camera.zoom(10000); near(camera.distance,1.4);
        camera.zoom(-10000); near(camera.distance,12);
        (void)comparison_parameters(*geometry,camera,713,397,{0,1},.1f,0);
        for (auto size:std::array<std::array<unsigned,2>,6>{{{1,1},{320,200},{1280,800},{713,397},{1120,630},{2,2}}}) {
            const auto l=comparison_layout(size[0],size[1],slice.extent);
            for (const auto& r:l.cards) require(r.width && r.height && r.x+r.width<=size[0] && r.y+r.height<=size[1],"Comparison card exceeds window bounds.");
            for (const auto& r:l.plots) require(r.width && r.height && r.x+r.width<=size[0] && r.y+r.height<=size[1],"Comparison plot exceeds window bounds.");
            if (size[0]==1280) {
                require(l.mesh.contains(300,200) && !l.mesh.contains(900,200),"Camera hit area overlaps heatmap.");
                require(std::abs(double(l.plots[0].width)/l.plots[0].height-slice.extent[0]/slice.extent[1])<.01,"Physical slice aspect changed.");
            }
        }
        HeatmapData data; data.geometry=geometry; data.resolution={2,2}; data.physical_extent=slice.extent; data.values.assign(12,0);
        validate_heatmap(data); data.comparison=true; rejects([&]{validate_heatmap(data);}); data.comparison=false;
        data.methods={3,1}; validate_heatmap(data);
        (void)comparison_parameters(*geometry,camera,1280,800,{3,1},.1f,0);
        data.methods={4,1}; rejects([&]{validate_heatmap(data);}); data.methods={0,1};
        data.values.pop_back(); rejects([&]{validate_heatmap(data);});
        rejects([&]{(void)comparison_parameters(*geometry,camera,1280,800,{1,1},.1f,0);});
        rejects([&]{(void)comparison_parameters(*geometry,camera,1280,800,{1,2},0,0);});
        rejects([&]{camera.zoom(std::numeric_limits<double>::infinity());});
        std::cout<<"Normalized geometry, linked world-space plane, orthonormal camera, orbit/zoom limits, layout/aspect and metadata passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
