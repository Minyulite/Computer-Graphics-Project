#include "algorithms/brute_force/brute_force.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>

namespace {
using winding::Vec3;
using winding::Mesh;
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
Vec3 subtract(const Vec3& a, const Vec3& b) { return {a[0]-b[0], a[1]-b[1], a[2]-b[2]}; }
double dot(const Vec3& a, const Vec3& b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
Vec3 cross(const Vec3& a, const Vec3& b) { return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]}; }

// Independent test oracle: unnormalized determinant/length formula and the C++
// library's atan2. Not linked into the application or used as a timed baseline.
double oracle(const Mesh& mesh, const Vec3& point) {
    const auto query = winding::fp32_coordinates(point);
    double sum = 0;
    for (const auto& f : mesh.triangles) {
        const auto a = subtract(winding::fp32_coordinates(mesh.vertices[f[0]]), query);
        const auto b = subtract(winding::fp32_coordinates(mesh.vertices[f[1]]), query);
        const auto c = subtract(winding::fp32_coordinates(mesh.vertices[f[2]]), query);
        const double la = std::sqrt(dot(a, a)), lb = std::sqrt(dot(b, b)), lc = std::sqrt(dot(c, c));
        sum += 2 * std::atan2(dot(a, cross(b, c)), la*lb*lc + dot(a,b)*lc + dot(b,c)*la + dot(c,a)*lb);
    }
    return sum / (4 * std::numbers::pi);
}
void near(double actual, double expected, double tolerance, const char* label) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance) {
        throw std::runtime_error(std::string(label) + ": expected " + std::to_string(expected) + ", received " + std::to_string(actual));
    }
}
template<class Call> void rejects(Call call) {
    try { call(); } catch (const std::exception&) { return; }
    throw std::runtime_error("Invalid brute-force input was accepted.");
}
void exercise(const winding::VulkanContext& context, const std::filesystem::path& shader_directory, winding::Precision precision) {
    const bool fp64 = precision == winding::Precision::fp64;
    const auto shader = shader_directory / (fp64 ? "brute_force_fp64.comp.spv" : "brute_force_fp32.comp.spv");
    const double tolerance = fp64 ? 2e-12 : 2e-5;
    winding::BruteForceOptions options;
    options.precision = precision;
    Mesh octant{{{1,0,0}, {0,1,0}, {0,0,1}}, {{0,1,2}}};
    std::vector<Vec3> points{{0,0,0}, {.25,.25,.25}, {1,1,1}, {-.5,-.5,-.5}, {8,-4,2}, {.75,.75,.75}};
    auto result = winding::brute_force(context, octant, points, shader, options);
    near(result.values[0], .125, tolerance, "One triangle subtending an octant");
    for (std::size_t i = 0; i < points.size(); ++i) near(result.values[i], oracle(octant, points[i]), tolerance, "Fractional triangle winding");
    require(result.dispatches == 1 && std::isfinite(result.compute_ms) && result.compute_ms >= 0, "Dispatch accounting or GPU timestamps failed.");
    std::swap(octant.triangles[0][1], octant.triangles[0][2]);
    result = winding::brute_force(context, octant, points, shader, options);
    near(result.values[0], -.125, tolerance, "Reversed triangle");

    Mesh tetra{{{0,0,0}, {1,0,0}, {0,1,0}, {0,0,1}}, {{0,2,1}, {0,1,3}, {0,3,2}, {1,2,3}}};
    points = {{.125,.125,.125}, {2,2,2}, {-.25,.25,.25}, {.25,.25,.4999}, {.25,.25,.5001}};
    options.query_batch = 3; options.face_batch = 1;
    result = winding::brute_force(context, tetra, points, shader, options);
    require(result.dispatches == 8, "Query/face batching skipped work.");
    for (std::size_t i = 0; i < points.size(); ++i) near(result.values[i], i == 0 || i == 3 ? 1 : 0, tolerance, "Closed tetrahedron");
    const auto original_faces = tetra.triangles;
    tetra.triangles.insert(tetra.triangles.end(), original_faces.begin(), original_faces.end());
    result = winding::brute_force(context, tetra, points, shader, options);
    near(result.values[0], 2, tolerance, "Duplicated shell must not clamp winding");
    tetra.triangles = original_faces;
    tetra.triangles.pop_back();
    result = winding::brute_force(context, tetra, points, shader, options);
    for (std::size_t i = 0; i < points.size(); ++i) near(result.values[i], oracle(tetra, points[i]), tolerance, "Open tetrahedron");

    // Non-integer fields exercise all atan2 quadrants and cancellation. A batch
    // boundary at query 31/62 and face 17 verifies carried sums and tail lanes.
    std::mt19937 generator(4729);
    std::uniform_real_distribution<double> random(-3, 3);
    Mesh soup;
    for (std::uint32_t f = 0; f < 129; ++f) {
        for (int j = 0; j < 3; ++j) soup.vertices.push_back({random(generator), random(generator), random(generator)});
        soup.triangles.push_back({3*f, 3*f+1, 3*f+2});
    }
    points.clear();
    for (int i = 0; i < 65; ++i) points.push_back({random(generator), random(generator), random(generator)});
    options.query_batch = 31; options.face_batch = 17;
    result = winding::brute_force(context, soup, points, shader, options);
    require(result.dispatches == 24, "Partial workgroups or face tiles were miscounted.");
    for (std::size_t i = 0; i < points.size(); ++i) near(result.values[i], oracle(soup, points[i]), tolerance, "Random triangle soup versus independent atan2 oracle");
    // Unwelding changes topology, not the triangle geometry or winding field.
    Mesh welded_soup;
    welded_soup.vertices = tetra.vertices;
    for (std::size_t i = 0; i < 1025; ++i) welded_soup.triangles.push_back(original_faces[i % 4]);
    points = {{.125,.125,.125}};
    options.query_batch = 256; options.face_batch = 1024;
    result = winding::brute_force(context, welded_soup, points, shader, options);
    require(result.dispatches == 2, "Checkpoint 14 face-tile boundary did not run.");
    near(result.values[0], oracle(welded_soup, points[0]), fp64 ? 2e-10 : 2e-4, "Checkpoint 14 face-tile carry");
    // Checkpoint 15 default tiling (2,048 queries x 128 faces): 2,049 queries and
    // 1,025 faces cross both a query-batch and eight face-tile boundaries. The
    // per-query face order is unchanged, so both tilings must agree.
    {
        std::vector<Vec3> many;
        for (int i = 0; i < 2049; ++i) many.push_back({random(generator), random(generator), random(generator)});
        winding::BruteForceOptions defaults; defaults.precision = precision;
        require(defaults.query_batch == 2048 && defaults.face_batch == 128, "Checkpoint 15 default tiling changed.");
        const auto tiled = winding::brute_force(context, welded_soup, many, shader, defaults);
        const auto legacy = winding::brute_force(context, welded_soup, many, shader, options);
        require(tiled.dispatches == 18 && legacy.dispatches == 18, "Default query/face tiles were miscounted.");
        require(tiled.submissions == 1, "18 default dispatches should share one submission.");
        std::size_t identical = 0;
        for (std::size_t i = 0; i < many.size(); ++i) {
            const auto a = tiled.values[i], b = legacy.values[i];
            if (!std::isfinite(a) || !std::isfinite(b)) { require(!std::isfinite(a) && !std::isfinite(b), "Tilings disagree on finiteness."); continue; }
            // Inside the tetrahedron the duplicated shell winds 256 times; scale tolerances.
            const double scale = std::max(1.0, std::abs(b));
            near(a, b, scale * (fp64 ? 1e-12 : 1e-6), "Default tiling versus checkpoint 14 tiling");
            if (i % 128 == 0) near(a, oracle(welded_soup, many[i]), scale * (fp64 ? 2e-10 : 2e-4), "Default tiling versus independent oracle");
            identical += a == b;
        }
        std::cout << (fp64 ? "FP64" : "FP32") << " default tiling: " << identical << '/' << many.size() << " values bitwise identical to 256x1024.\n";
    }
    Mesh unwelded;
    for (const auto& f : original_faces) {
        const auto base = static_cast<std::uint32_t>(unwelded.vertices.size());
        for (auto v : f) unwelded.vertices.push_back(tetra.vertices[v]);
        unwelded.triangles.push_back({base, base+1, base+2});
    }
    result = winding::brute_force(context, unwelded, points, shader, options);
    near(result.values[0], 1, tolerance, "Unwelded tetrahedron");
    Mesh triangle{{{0,0,0}, {1,0,0}, {0,1,0}}, {{0,1,2}}};
    points = {{0,0,0}, {.25,.25,0}, {2,2,0}, {.25,.25,.0001}, {.25,.25,-.0001}};
    result = winding::brute_force(context, triangle, points, shader, options);
    require(!std::isfinite(result.values[0]) && !std::isfinite(result.values[1]), "Exact vertex/face queries must be marked ambiguous.");
    near(result.values[2], 0, tolerance, "Coplanar point outside triangle");
    for (std::size_t i = 3; i < points.size(); ++i) near(result.values[i], oracle(triangle, points[i]), tolerance, "Near-plane triangle");
    unsigned pumps = 0;
    options.keep_going = [&] { return ++pumps < 5; };
    bool cancelled = false;
    try { (void)winding::brute_force(context, triangle, points, shader, options); }
    catch (const winding::BruteForceCancelled&) { cancelled = true; }
    require(cancelled && pumps == 5, "A completed GPU tile did not yield to cancellation.");
    options.keep_going = {};
    result = winding::brute_force(context, triangle, points, shader, options);
    near(result.values[3], oracle(triangle, points[3]), tolerance, "GPU queue reuse after cancellation");
    options.query_batch = 0;
    rejects([&] { (void)winding::brute_force(context, triangle, points, shader, options); });
    options.query_batch = 257;
    rejects([&] { (void)winding::brute_force(context, triangle, points, shader, options); });
    options.query_batch = 256;
    triangle.triangles[0][0] = 99;
    rejects([&] { (void)winding::brute_force(context, triangle, points, shader, options); });
    std::cout << (fp64 ? "FP64" : "FP32") << " analytic, open, reversed, duplicated, soup, batching, surface, and rejection checks passed.\n";
}
} // namespace

int main(int argc, char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc != 2) throw std::runtime_error("Pass the compiled shader directory.");
        {
            winding::ContextOptions options;
            options.validation = true;
            winding::VulkanContext context(options, messages);
            exercise(context, argv[1], winding::Precision::fp32);
            if (context.device_info().shader_float64) exercise(context, argv[1], winding::Precision::fp64);
            else std::cout << "FP64 checks unavailable on this GPU.\n";
        }
        rejects([] { (void)winding::fp32_coordinates({std::numeric_limits<double>::infinity(), 0, 0}); });
        rejects([] { (void)winding::fp32_coordinates({1e100, 0, 0}); });
        require(messages.errors.load() == 0 && messages.warnings.load() == 0, "Vulkan validation reported errors/warnings.");
        std::cout << "Brute-force GPU checks passed; zero validation errors/warnings.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
