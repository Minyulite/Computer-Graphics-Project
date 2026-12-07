#pragma once
#include "app/testcase.hpp"

namespace winding {
struct SliceMotion {
    Vec3 normal{};
    double minimum = 0, maximum = 0;
};
SliceMotion slice_motion(const Slice& slice, const Mesh& mesh);
Slice translated_slice(const Slice& slice, const Vec3& normal, double offset);
} // namespace winding
