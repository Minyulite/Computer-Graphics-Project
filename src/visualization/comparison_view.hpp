#pragma once
#include "app/testcase.hpp"
#include <memory>

namespace winding {
using ViewFloat4=std::array<float,4>;
using ViewUint4=std::array<std::uint32_t,4>;
struct ViewRect {
    std::uint32_t x=0,y=0,width=1,height=1;
    bool contains(int px,int py) const;
};
struct ComparisonGeometry {
    Mesh mesh; // Display-only normalized copy of effective FP32 geometry.
    Slice slice; // Same transformation as mesh; axes unchanged.
    Vec3 normal{};
    double world_scale=1;
};
std::shared_ptr<const ComparisonGeometry> comparison_geometry(const Mesh& mesh,const Slice& slice);
struct OrbitCamera {
    double yaw=.75,pitch=.42,distance=4.2;
    void orbit(double dx,double dy);
    void zoom(double wheel_steps);
};
struct ComparisonLayout {
    ViewRect mesh;
    std::array<ViewRect,3> plots,bars;
    std::array<ViewRect,4> cards;
};
ComparisonLayout comparison_layout(std::uint32_t width,std::uint32_t height,const std::array<double,2>& extent);
struct ComparisonParameters {
    ViewFloat4 eye,forward,right,up;
    ViewFloat4 plane_origin,plane_u,plane_v;
    ViewUint4 mesh_rect;
    std::array<ViewUint4,3> plots,bars;
    std::array<ViewUint4,4> cards;
    ViewUint4 meta; // Two method IDs, font scale, error-label length.
    ViewFloat4 scales; // Error maximum, tangent of half FOV, reserved.
    std::array<ViewUint4,2> error_text;
};
static_assert(sizeof(ComparisonParameters)==352);
ComparisonParameters comparison_parameters(const ComparisonGeometry& geometry,const OrbitCamera& camera,
    std::uint32_t width,std::uint32_t height,const std::array<std::uint32_t,2>& methods,float error_max,double displayed_offset);
} // namespace winding
