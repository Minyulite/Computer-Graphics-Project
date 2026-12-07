#include "app/slice_motion.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace winding {
SliceMotion slice_motion(const Slice& slice, const Mesh& mesh) {
    if (mesh.vertices.empty()) throw std::runtime_error("Slice motion requires a nonempty mesh.");
    const auto& u = slice.axis_u; const auto& v = slice.axis_v;
    Vec3 normal{u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0]};
    const double length = std::hypot(normal[0], normal[1], normal[2]);
    if (!std::isfinite(length) || length == 0) throw std::runtime_error("Cannot determine slice normal.");
    for (auto& component : normal) component /= length;
    double minimum = 0, maximum = 0; // Include the original plane.
    for (const auto& point : mesh.vertices) {
        double projection = 0;
        for (std::size_t i = 0; i < 3; ++i) projection += (point[i]-slice.origin[i])*normal[i];
        if (!std::isfinite(projection)) throw std::runtime_error("Slice projection overflowed.");
        minimum = std::min(minimum, projection); maximum = std::max(maximum, projection);
    }
    const double margin = std::max((maximum-minimum)*.05, std::max(slice.extent[0], slice.extent[1])*.01);
    if (!std::isfinite(margin) || !std::isfinite(minimum-margin) || !std::isfinite(maximum+margin) || margin <= 0) {
        throw std::runtime_error("Slice motion range is not representable.");
    }
    return {normal, minimum-margin, maximum+margin};
}

Slice translated_slice(const Slice& slice, const Vec3& normal, double offset) {
    if (!std::isfinite(offset)) throw std::runtime_error("Slice offset must be finite.");
    auto result = slice;
    for (std::size_t i = 0; i < 3; ++i) {
        result.origin[i] += normal[i]*offset;
        if (!std::isfinite(result.origin[i])) throw std::runtime_error("Translated slice origin overflowed.");
    }
    return result;
}
} // namespace winding
