#include "app/slice_motion.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
void near(double a, double b) { require(std::abs(a-b) < 1e-12, "Slice position or range is incorrect."); }
}
int main() {
    try {
        winding::Slice slice{{0,0,1}, {1,0,0}, {0,1,0}, {7.5,4.21875}, {64,36}};
        winding::Mesh mesh{{{0,0,-2}, {0,0,2}, {-2,0,0}, {2,0,0}} , {}};
        const auto motion = winding::slice_motion(slice, mesh);
        near(motion.normal[0],0); near(motion.normal[1],0); near(motion.normal[2],1);
        near(motion.minimum,-3.2); near(motion.maximum,1.2);
        const auto moved = winding::translated_slice(slice, motion.normal, -2);
        near(moved.origin[2],-1);
        require(moved.axis_u == slice.axis_u && moved.axis_v == slice.axis_v && moved.extent == slice.extent &&
                moved.resolution == slice.resolution, "Moving the slice changed its basis or sampling grid.");
        const double h = std::sqrt(.5);
        slice.axis_u = {h,h,0}; slice.axis_v = {0,0,1};
        const auto oblique = winding::slice_motion(slice, mesh);
        near(oblique.normal[0], h); near(oblique.normal[1], -h); near(oblique.normal[2],0);
        const auto shifted = winding::translated_slice(slice, oblique.normal,2);
        near(shifted.origin[0],2*h); near(shifted.origin[1],-2*h); near(shifted.origin[2],1);
        require(oblique.minimum < -2*h && oblique.maximum > 2*h, "Oblique range does not extend beyond the mesh.");
        std::cout << "Axis-aligned and oblique slice motion checks passed.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
