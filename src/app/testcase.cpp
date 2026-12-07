#include "app/testcase.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace winding {
namespace {
using Json = nlohmann::json;

[[noreturn]] void invalid(const std::string& field, const std::string& reason) {
    throw std::runtime_error(field + ": " + reason);
}

std::string text(const Json& value, const std::string& field) {
    if (!value.is_string()) invalid(field, "expected a string");
    return value.get<std::string>();
}

double number(const Json& value, const std::string& field) {
    if (!value.is_number()) invalid(field, "expected a finite number");
    const auto result = value.get<double>();
    if (!std::isfinite(result)) invalid(field, "expected a finite number");
    return result;
}

std::uint32_t integer(const Json& value, const std::string& field, bool allow_zero = false) {
    if ((!value.is_number_integer() && !value.is_number_unsigned()) || value < 0 ||
        value > std::numeric_limits<std::uint32_t>::max()) invalid(field, "expected a 32-bit non-negative integer");
    const auto result = value.get<std::uint32_t>();
    if (!allow_zero && result == 0) invalid(field, "must be positive");
    return result;
}

void array_size(const Json& value, std::size_t size, const std::string& field) {
    if (!value.is_array() || value.size() != size) invalid(field, "expected an array of " + std::to_string(size) + " values");
}

Vec3 vector3(const Json& value, const std::string& field, bool unit = false) {
    array_size(value, 3, field);
    Vec3 result{};
    for (std::size_t k = 0; k < 3; ++k) result[k] = number(value[k], field);
    if (unit && std::abs(std::hypot(result[0], result[1], result[2]) - 1.0) > 1e-6) {
        invalid(field, "must be a unit vector; input is not normalized automatically");
    }
    return result;
}

std::filesystem::path relative_asset(const Json& value, const std::filesystem::path& base, const std::string& field) {
    const auto name = text(value, field);
    const auto path = std::filesystem::path(std::u8string(name.begin(), name.end()));
    if (name.empty() || name.find('\0') != std::string::npos || path.is_absolute() || path.has_root_name() || path.has_root_directory()) {
        invalid(field, "expected a non-empty relative file path");
    }
    return (base / path).lexically_normal();
}

bool known_method(const std::string& name) {
    return name == "brute_force" || name == "paper_robust" || name == "ray_retry";
}
} // namespace

TestCase load_case(const std::filesystem::path& path) {
    try {
        std::ifstream input(path);
        if (!input) throw std::runtime_error("cannot open manifest");
        const Json data = Json::parse(input); // Reject trailing content and malformed JSON.
        if (!data.is_object()) invalid("manifest", "expected an object");
        if (integer(data.at("schema_version"), "schema_version") != 1) invalid("schema_version", "only version 1 is supported");
        if (text(data.at("status"), "status") != "ready") invalid("status", "case must be ready; draft inputs are unresolved");
        TestCase result;
        result.manifest_path = std::filesystem::absolute(path).lexically_normal();
        const auto base = result.manifest_path.parent_path();
        result.id = text(data.at("id"), "id");
        if (result.id.empty()) invalid("id", "must not be empty");
        result.purpose = text(data.at("purpose"), "purpose");
        result.mesh_path = relative_asset(data.at("mesh"), base, "mesh");
        const auto& comparison = data.at("comparison");
        array_size(comparison, 2, "comparison");
        for (std::size_t i = 0; i < 2; ++i) {
            result.comparison[i] = text(comparison[i], "comparison");
            if (!known_method(result.comparison[i])) invalid("comparison", "unknown method '" + result.comparison[i] + "'");
        }
        if (result.comparison[0] == result.comparison[1]) invalid("comparison", "choose two distinct methods");
        const auto& slice = data.at("slice");
        result.slice.origin = vector3(slice.at("origin"), "slice.origin");
        result.slice.axis_u = vector3(slice.at("axis_u"), "slice.axis_u", true);
        result.slice.axis_v = vector3(slice.at("axis_v"), "slice.axis_v", true);
        double dot = 0.0;
        for (std::size_t k = 0; k < 3; ++k) dot += result.slice.axis_u[k] * result.slice.axis_v[k];
        if (std::abs(dot) > 1e-6) invalid("slice", "axis_u and axis_v must be orthogonal");
        array_size(slice.at("extent"), 2, "slice.extent");
        array_size(slice.at("resolution"), 2, "slice.resolution");
        for (std::size_t k = 0; k < 2; ++k) {
            result.slice.extent[k] = number(slice["extent"][k], "slice.extent");
            if (result.slice.extent[k] <= 0.0) invalid("slice.extent", "must be positive");
            result.slice.resolution[k] = integer(slice["resolution"][k], "slice.resolution");
        }
        result.ray_direction = vector3(data.at("ray_direction"), "ray_direction", true);
        const auto& retry = data.at("retry");
        const bool needs_retry = result.comparison[0] == "ray_retry" || result.comparison[1] == "ray_retry";
        if (retry.is_null() && needs_retry) invalid("retry", "ray_retry requires settings");
        if (!retry.is_null()) {
            RetrySettings settings;
            settings.barycentric_epsilon = number(retry.at("barycentric_epsilon"), "retry.barycentric_epsilon");
            if (settings.barycentric_epsilon < 0.0 || settings.barycentric_epsilon > 1.0) invalid("retry.barycentric_epsilon", "must lie in [0, 1]");
            settings.max_retries = integer(retry.at("max_retries"), "retry.max_retries", true);
            const auto& directions = retry.at("directions");
            if (!directions.is_array()) invalid("retry.directions", "expected an array");
            for (const auto& direction : directions) settings.directions.push_back(vector3(direction, "retry.directions", true));
            if (settings.max_retries > settings.directions.size()) invalid("retry.directions", "fewer directions than max_retries");
            if (text(retry.at("fallback"), "retry.fallback") != "brute_force") invalid("retry.fallback", "only brute_force is supported");
            result.retry = std::move(settings);
        }
        const auto& evaluation = data.at("evaluation");
        if (text(evaluation.at("reference_precision"), "evaluation.reference_precision") != "float64") {
            invalid("evaluation.reference_precision", "only float64 is supported by the input contract");
        }
        result.surface_exclusion_distance = number(evaluation.at("surface_exclusion_distance"), "evaluation.surface_exclusion_distance");
        if (result.surface_exclusion_distance < 0.0) invalid("evaluation.surface_exclusion_distance", "must not be negative");
        result.classification_threshold = number(evaluation.at("classification_threshold"), "evaluation.classification_threshold");
        if (!evaluation.at("expected_samples").is_null()) {
            result.expected_samples_path = relative_asset(evaluation["expected_samples"], base, "evaluation.expected_samples");
        }
        return result;
    } catch (const std::exception& error) {
        throw std::runtime_error(path.string() + ": " + error.what());
    }
}

std::vector<ExpectedSample> load_expected_samples(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open expected samples: " + path.string());
    auto fail = [&](std::size_t line, const char* message) {
        throw std::runtime_error(path.string() + ":" + std::to_string(line) + ": " + message);
    };
    std::string line;
    if (!std::getline(input, line)) fail(1, "missing CSV header");
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != "x,y,z,w_expected") fail(1, "expected header x,y,z,w_expected");
    std::vector<ExpectedSample> samples;
    std::size_t line_number = 1;
    while (std::getline(input, line)) {
        ++line_number;
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        if (std::count(line.begin(), line.end(), ',') != 3) fail(line_number, "expected four numeric CSV fields");
        std::replace(line.begin(), line.end(), ',', ' ');
        std::istringstream record(line);
        record.imbue(std::locale::classic());
        ExpectedSample sample;
        if (!(record >> sample.position[0] >> sample.position[1] >> sample.position[2] >> sample.winding) ||
            !std::isfinite(sample.winding) || !std::all_of(sample.position.begin(), sample.position.end(), [](double x) { return std::isfinite(x); })) {
            fail(line_number, "expected four finite numeric values");
        }
        std::string extra;
        if (record >> extra) fail(line_number, "unexpected data after CSV values");
        samples.push_back(sample);
    }
    if (input.bad()) throw std::runtime_error("Failed while reading samples: " + path.string());
    if (samples.empty()) throw std::runtime_error("Expected-sample CSV has no samples: " + path.string());
    return samples;
}

Vec3 slice_point(const Slice& slice, std::uint32_t column, std::uint32_t row) {
    if (slice.resolution[0] == 0 || slice.resolution[1] == 0 || column >= slice.resolution[0] || row >= slice.resolution[1]) {
        throw std::out_of_range("Slice pixel is out of range.");
    }
    const double u = ((static_cast<double>(column) + 0.5) / slice.resolution[0] - 0.5) * slice.extent[0];
    const double v = ((static_cast<double>(row) + 0.5) / slice.resolution[1] - 0.5) * slice.extent[1];
    Vec3 result{};
    for (std::size_t k = 0; k < 3; ++k) result[k] = slice.origin[k] + u * slice.axis_u[k] + v * slice.axis_v[k];
    if (!std::all_of(result.begin(), result.end(), [](double x) { return std::isfinite(x); })) {
        throw std::runtime_error("Slice coordinates overflow at the requested pixel.");
    }
    return result;
}

void print_case_report(std::ostream& output, const TestCase& testcase, const Mesh& mesh,
                       const MeshStatistics& stats, std::optional<std::size_t> expected_count) {
    const auto previous_precision = output.precision();
    output << std::setprecision(std::numeric_limits<double>::max_digits10);
    output << "\nTestcase: " << testcase.id << "\nManifest: " << testcase.manifest_path.string()
           << "\nMesh: " << testcase.mesh_path.string() << "\nComparison: " << testcase.comparison[0] << " vs " << testcase.comparison[1]
           << "\nVertices: " << mesh.vertices.size() << "\nTriangles: " << mesh.triangles.size()
           << "\nEdges: " << stats.edges << "\nOriented boundary edges |B|: " << stats.boundary_edges
           << "\nBoundary ratio |B|/|F|: " << stats.boundary_ratio
           << "\nNon-manifold edges: " << stats.non_manifold_edges
           << "\nOrientation-inconsistent edges: " << stats.orientation_inconsistent_edges
           << "\nDegenerate faces: " << stats.degenerate_faces
           << "\nEuler characteristic: " << stats.euler_characteristic
           << "\nSigned volume diagnostic: " << stats.signed_volume
           << "\nBounds: [" << stats.minimum[0] << ", " << stats.minimum[1] << ", " << stats.minimum[2]
           << "] to [" << stats.maximum[0] << ", " << stats.maximum[1] << ", " << stats.maximum[2] << "]"
           << "\nSlice: " << testcase.slice.resolution[0] << " x " << testcase.slice.resolution[1]
           << " (" << std::uint64_t{testcase.slice.resolution[0]} * testcase.slice.resolution[1] << " queries)";
    if (expected_count) output << "\nExpected samples loaded: " << *expected_count;
    else output << "\nExpected samples: not supplied; numerical reference still required before evaluation";
    const auto first = slice_point(testcase.slice, 0, 0);
    output << "\nFirst pixel center (CPU double): [" << first[0] << ", " << first[1] << ", " << first[2] << "]"
           << "\nInput inspection complete. No winding-number calculation has run.\n";
    output.precision(previous_precision);
}

} // namespace winding
