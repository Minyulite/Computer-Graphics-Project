#include "visualization/comparison_view.hpp"
#include "app/slice_motion.hpp"
#include "algorithms/brute_force/brute_force.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace winding {
namespace {
ViewFloat4 pack(const Vec3& p,double w=0) {
    const auto q=fp32_coordinates(p); const auto tail=fp32_coordinates({w,0,0});
    return {float(q[0]),float(q[1]),float(q[2]),float(tail[0])};
}
ViewUint4 pack(const ViewRect& r) { return {r.x,r.y,r.width,r.height}; }
Vec3 cross(const Vec3& a,const Vec3& b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
}
bool ViewRect::contains(int px,int py) const {
    return px>=0 && py>=0 && std::uint32_t(px)>=x && std::uint32_t(py)>=y &&
        std::uint32_t(px)-x<width && std::uint32_t(py)-y<height;
}
std::shared_ptr<const ComparisonGeometry> comparison_geometry(const Mesh& mesh,const Slice& slice) {
    if (mesh.vertices.empty() || mesh.triangles.empty()) throw std::runtime_error("Comparison geometry needs a mesh.");
    auto g=std::make_shared<ComparisonGeometry>();
    auto minimum=fp32_coordinates(mesh.vertices.front()),maximum=minimum;
    for (const auto& v:mesh.vertices) {
        const auto q=fp32_coordinates(v);
        for (unsigned j=0;j<3;++j) { minimum[j]=std::min(minimum[j],q[j]); maximum[j]=std::max(maximum[j],q[j]); }
    }
    Vec3 center{}; for (unsigned j=0;j<3;++j) center[j]=minimum[j]+(maximum[j]-minimum[j])*.5;
    const auto radius=std::hypot(maximum[0]-minimum[0],maximum[1]-minimum[1],maximum[2]-minimum[2])*.5;
    g->world_scale=radius>0 ? radius : 1;
    g->mesh.triangles=mesh.triangles; g->mesh.vertices.reserve(mesh.vertices.size());
    for (const auto& v:mesh.vertices) {
        auto q=fp32_coordinates(v); for (unsigned j=0;j<3;++j) q[j]=(q[j]-center[j])/g->world_scale;
        g->mesh.vertices.push_back(fp32_coordinates(q));
    }
    g->normal=slice_motion(slice,mesh).normal; g->slice=slice;
    for (unsigned j=0;j<3;++j) g->slice.origin[j]=(slice.origin[j]-center[j])/g->world_scale;
    for (auto& extent:g->slice.extent) {
        extent/=g->world_scale;
        if (!std::isfinite(extent) || extent<=0 || !std::isnormal(float(extent*.5)))
            throw std::runtime_error("Comparison slice extent is not representable.");
    }
    (void)pack(g->slice.origin); (void)pack(g->slice.axis_u); (void)pack(g->slice.axis_v);
    return g;
}
void OrbitCamera::orbit(double dx,double dy) {
    if (!std::isfinite(dx) || !std::isfinite(dy)) throw std::runtime_error("Invalid camera movement.");
    yaw=std::remainder(yaw-dx*.008,6.283185307179586); pitch=std::clamp(pitch+dy*.008,-1.45,1.45);
}
void OrbitCamera::zoom(double steps) {
    if (!std::isfinite(steps)) throw std::runtime_error("Invalid camera zoom.");
    distance=std::clamp(distance*std::pow(1.15,-std::clamp(steps,-100.,100.)),1.4,12.);
}
ComparisonLayout comparison_layout(std::uint32_t width,std::uint32_t height,const std::array<double,2>& extent) {
    if (!width || !height || !std::isfinite(extent[0]) || !std::isfinite(extent[1]) || extent[0]<=0 || extent[1]<=0)
        throw std::runtime_error("Invalid comparison layout dimensions.");
    ComparisonLayout l;
    const auto margin=std::min({12U,width/12,height/12}),bottom=std::min(48U,height/4),usable=height-bottom;
    for (unsigned i=0;i<4;++i) {
        const auto x=(i%2)*width/2+margin,y=(i/2)*usable/2+margin;
        const auto right=(i%2+1)*width/2,bottom_edge=(i/2+1)*usable/2;
        l.cards[i]={std::min(x,width-1),std::min(y,height-1),std::max(1U,right>x+margin ? right-x-margin : 1U),
            std::max(1U,bottom_edge>y+margin ? bottom_edge-y-margin : 1U)};
    }
    const auto inner=[&](ViewRect r,bool bar) {
        const auto header=std::min(28U,r.height/4),footer=bar ? std::min(36U,r.height/4) : 0U;
        r.y+=header; r.height=std::max(1U,r.height-header-footer); return r;
    };
    l.mesh=inner(l.cards[0],false);
    for (unsigned i=0;i<3;++i) {
        auto r=inner(l.cards[i+1],true);
        const auto aspect=extent[0]/extent[1];
        const auto w=std::clamp(std::uint32_t(std::min(double(r.width),r.height*aspect)),1U,r.width);
        const auto h=std::clamp(std::uint32_t(std::min(double(r.height),r.width/aspect)),1U,r.height);
        l.plots[i]={r.x+(r.width-w)/2,r.y+(r.height-h)/2,w,h};
        const auto& card=l.cards[i+1]; const auto footer=std::min(36U,card.height/4);
        l.bars[i]={l.plots[i].x,card.y+card.height-footer+std::min(3U,footer/4),w,std::min(10U,footer/3)};
    }
    return l;
}
ComparisonParameters comparison_parameters(const ComparisonGeometry& g,const OrbitCamera& camera,std::uint32_t width,std::uint32_t height,
    const std::array<std::uint32_t,2>& methods,float error_max,double offset) {
    if (!std::isnormal(error_max) || error_max<=0 || methods[0]>2 || methods[1]>2 || methods[0]==methods[1] ||
        !std::isfinite(camera.distance) || camera.distance<1.4 || camera.distance>12 || !std::isfinite(camera.yaw) ||
        !std::isfinite(camera.pitch) || std::abs(camera.pitch)>1.45 || !std::isfinite(offset))
        throw std::runtime_error("Invalid comparison camera, methods or error scale.");
    ComparisonParameters p{}; const auto l=comparison_layout(width,height,g.slice.extent);
    Vec3 eye{camera.distance*std::cos(camera.pitch)*std::cos(camera.yaw),camera.distance*std::cos(camera.pitch)*std::sin(camera.yaw),camera.distance*std::sin(camera.pitch)};
    Vec3 forward{}; for (unsigned j=0;j<3;++j) forward[j]=-eye[j]/camera.distance;
    auto right=cross(forward,{0,0,1}); const auto length=std::hypot(right[0],right[1],right[2]);
    for (auto& x:right) x/=length;
    p.eye=pack(eye); p.forward=pack(forward); p.right=pack(right); p.up=pack(cross(right,forward));
    auto origin=g.slice.origin; for (unsigned j=0;j<3;++j) origin[j]+=g.normal[j]*offset/g.world_scale;
    p.plane_origin=pack(origin); p.plane_u=pack(g.slice.axis_u,g.slice.extent[0]*.5); p.plane_v=pack(g.slice.axis_v,g.slice.extent[1]*.5);
    p.mesh_rect=pack(l.mesh);
    for (unsigned i=0;i<3;++i) { p.plots[i]=pack(l.plots[i]); p.bars[i]=pack(l.bars[i]); }
    for (unsigned i=0;i<4;++i) p.cards[i]=pack(l.cards[i]);
    std::ostringstream label; label<<std::uppercase<<std::scientific<<std::setprecision(1)<<error_max;
    const auto text=label.str(); if (text.size()>8) throw std::runtime_error("Error scale label is too long.");
    p.meta={methods[0],methods[1],width>=600 && height>=400 ? 2U : 1U,std::uint32_t(text.size())};
    p.scales={error_max,.41421356237f,0,0};
    for (std::size_t i=0;i<text.size();++i) p.error_text[i/4][i%4]=std::uint32_t(text[i]);
    return p;
}
} // namespace winding
