#pragma once

#include "mesh/mesh.hpp"

#include <array>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace winding {

struct Slice {
    Vec3 origin{}, axis_u{}, axis_v{};
    std::array<double, 2> extent{};
    std::array<std::uint32_t, 2> resolution{};
};

struct RetrySettings {
    double barycentric_epsilon = 0.0;
    std::uint32_t max_retries = 0;
    std::vector<Vec3> directions;
};

struct TestCase {
    std::filesystem::path manifest_path, mesh_path;
    std::optional<std::filesystem::path> expected_samples_path;
    std::string id, purpose;
    std::array<std::string, 2> comparison;
    Slice slice;
    Vec3 ray_direction{};
    std::optional<RetrySettings> retry;
    double surface_exclusion_distance = 0.0;
    double classification_threshold = 0.5;
};

struct ExpectedSample { Vec3 position{}; double winding = 0.0; };

TestCase load_case(const std::filesystem::path& path);
std::vector<ExpectedSample> load_expected_samples(const std::filesystem::path& path);
// CPU inspection in double precision. GPU query generation is a later checkpoint.
Vec3 slice_point(const Slice& slice, std::uint32_t column, std::uint32_t row);
void print_case_report(std::ostream& output, const TestCase& testcase, const Mesh& mesh,
                       const MeshStatistics& stats, std::optional<std::size_t> expected_count);

} // namespace winding
