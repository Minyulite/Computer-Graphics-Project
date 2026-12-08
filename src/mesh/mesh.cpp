#include "mesh/mesh.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace winding {
namespace {
[[noreturn]] void invalid_obj(const std::filesystem::path& path, std::size_t line, const std::string& reason) {
    throw std::runtime_error(path.string() + ":" + std::to_string(line) + ": " + reason);
}
} // namespace

Mesh load_obj(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open mesh: " + path.string() +
        ". If this is a scaling variant, generate its mesh with generate.py --parts scaling.");
    Mesh mesh;
    std::vector<std::size_t> face_lines;
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        line.erase(line.find('#') == std::string::npos ? line.size() : line.find('#'));
        std::istringstream record(line);
        record.imbue(std::locale::classic());
        std::string kind;
        if (!(record >> kind)) continue;
        if (kind == "v") {
            Vec3 position{};
            if (!(record >> position[0] >> position[1] >> position[2]) ||
                !std::all_of(position.begin(), position.end(), [](double x) { return std::isfinite(x); })) {
                invalid_obj(path, line_number, "vertex requires three finite coordinates");
            }
            if (mesh.vertices.size() >= std::numeric_limits<std::uint32_t>::max()) {
                invalid_obj(path, line_number, "mesh exceeds the 32-bit vertex index limit");
            }
            mesh.vertices.push_back(position);
        } else if (kind == "f") {
            Triangle face{};
            for (auto& index : face) {
                std::string token;
                if (!(record >> token)) invalid_obj(path, line_number, "face requires exactly three positive integer indices");
                std::uint32_t one_based = 0;
                const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), one_based);
                if (error != std::errc{} || end != token.data() + token.size() || one_based == 0) {
                    invalid_obj(path, line_number, "only positive OBJ indices without texture/normal suffixes are supported");
                }
                index = one_based - 1;
            }
            mesh.triangles.push_back(face);
            face_lines.push_back(line_number);
        } else {
            invalid_obj(path, line_number, "unsupported OBJ record '" + kind + "'; expected v or f");
        }
        std::string extra;
        if (record >> extra) invalid_obj(path, line_number, "extra fields; vertices need three coordinates and faces must be triangles");
    }
    if (input.bad()) throw std::runtime_error("Failed while reading mesh: " + path.string());
    if (mesh.vertices.empty() || mesh.triangles.empty()) throw std::runtime_error("Mesh must contain vertices and triangles: " + path.string());
    for (std::size_t i = 0; i < mesh.triangles.size(); ++i) {
        for (const auto index : mesh.triangles[i]) {
            if (index >= mesh.vertices.size()) invalid_obj(path, face_lines[i], "face index exceeds the vertex count");
        }
    }
    return mesh;
}

MeshStatistics analyze_mesh(const Mesh& mesh) {
    if (mesh.vertices.empty() || mesh.triangles.empty()) throw std::runtime_error("Cannot analyze an empty mesh.");
    struct EdgeUse { std::uint64_t forward = 0, backward = 0; };
    std::unordered_map<std::uint64_t, EdgeUse> edges;
    edges.reserve(mesh.triangles.size() * 2);
    std::vector<bool> used(mesh.vertices.size(), false);
    MeshStatistics stats;
    stats.minimum = stats.maximum = mesh.vertices.front();
    for (const auto& vertex : mesh.vertices) {
        for (std::size_t k = 0; k < 3; ++k) {
            if (!std::isfinite(vertex[k])) throw std::runtime_error("Non-finite mesh coordinate.");
            stats.minimum[k] = std::min(stats.minimum[k], vertex[k]);
            stats.maximum[k] = std::max(stats.maximum[k], vertex[k]);
        }
    }
    long double six_volume = 0.0L;
    for (const auto& triangle : mesh.triangles) {
        for (const auto index : triangle) {
            if (index >= mesh.vertices.size()) throw std::runtime_error("Invalid triangle index during mesh analysis.");
            used[index] = true;
        }
        for (std::size_t i = 0; i < 3; ++i) {
            const auto a = triangle[i], b = triangle[(i + 1) % 3];
            const auto lo = std::min(a, b), hi = std::max(a, b);
            auto& edge = edges[(std::uint64_t{lo} << 32) | hi];
            if (a < b) ++edge.forward;
            else ++edge.backward;
        }
        const auto& a = mesh.vertices[triangle[0]];
        const auto& b = mesh.vertices[triangle[1]];
        const auto& c = mesh.vertices[triangle[2]];
        const Vec3 ab{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const Vec3 ac{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        const Vec3 normal{ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2], ab[0] * ac[1] - ab[1] * ac[0]};
        if (!std::all_of(normal.begin(), normal.end(), [](double x) { return std::isfinite(x); })) {
            throw std::runtime_error("Mesh coordinate range overflows the topology diagnostics.");
        }
        if (normal == Vec3{}) ++stats.degenerate_faces;
        six_volume += static_cast<long double>(a[0]) * (static_cast<long double>(b[1]) * c[2] - static_cast<long double>(b[2]) * c[1])
                    + static_cast<long double>(a[1]) * (static_cast<long double>(b[2]) * c[0] - static_cast<long double>(b[0]) * c[2])
                    + static_cast<long double>(a[2]) * (static_cast<long double>(b[0]) * c[1] - static_cast<long double>(b[1]) * c[0]);
    }
    stats.edges = edges.size();
    for (const auto& [key, edge] : edges) {
        (void)key;
        const auto total = edge.forward + edge.backward;
        const auto imbalance = edge.forward > edge.backward ? edge.forward - edge.backward : edge.backward - edge.forward;
        stats.boundary_edges += imbalance;
        if (total == 1) ++stats.edges_used_once;
        if (total > 2) ++stats.non_manifold_edges;
        if (total == 2 && imbalance == 2) ++stats.orientation_inconsistent_edges;
    }
    stats.boundary_ratio = static_cast<double>(stats.boundary_edges) / static_cast<double>(mesh.triangles.size());
    stats.euler_characteristic = static_cast<std::int64_t>(std::count(used.begin(), used.end(), true))
                              - static_cast<std::int64_t>(stats.edges) + static_cast<std::int64_t>(mesh.triangles.size());
    stats.signed_volume = static_cast<double>(six_volume / 6.0L);
    if (!std::isfinite(stats.signed_volume)) throw std::runtime_error("Mesh coordinate range overflows the volume diagnostic.");
    return stats;
}

} // namespace winding
