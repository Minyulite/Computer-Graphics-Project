#include "app/testcase.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;

void require(bool condition, const std::string& reason) {
    if (!condition) throw std::runtime_error(reason);
}

template <typename Call>
void rejected(Call call, const std::string& needle) {
    try { call(); }
    catch (const std::exception& error) {
        require(std::string(error.what()).find(needle) != std::string::npos,
                "Unexpected diagnostic: " + std::string(error.what()));
        return;
    }
    throw std::runtime_error("Expected rejection containing: " + needle);
}

void write(const fs::path& path, const std::string& content) {
    fs::create_directories(path.parent_path());
    std::ofstream output(path);
    output << content;
    require(static_cast<bool>(output), "Could not write fixture: " + path.string());
}

void mesh_checks(const fs::path& directory) {
    const auto path = directory / "mesh.obj";
    write(path, "# tetrahedron\nv 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\nf 1 3 2\nf 1 2 4\nf 2 3 4\nf 3 1 4 # orientation preserved\n");
    const auto tetra = winding::load_obj(path);
    require(tetra.triangles.front() == winding::Triangle{0, 2, 1}, "Face orientation changed during loading.");
    const auto stats = winding::analyze_mesh(tetra);
    require(stats.boundary_edges == 0 && stats.edges == 6 && stats.euler_characteristic == 2,
            "Closed tetrahedron topology mismatch.");
    require(std::abs(stats.signed_volume - 1.0 / 6.0) < 1e-14, "Tetrahedron signed volume mismatch.");
    auto open = tetra;
    open.triangles.erase(open.triangles.begin());
    require(winding::analyze_mesh(open).boundary_edges == 3, "Removing a face must expose three oriented edges.");

    winding::Mesh soup;
    for (const auto& face : tetra.triangles) {
        const auto base = static_cast<std::uint32_t>(soup.vertices.size());
        for (const auto index : face) soup.vertices.push_back(tetra.vertices[index]);
        soup.triangles.push_back({base, base + 1, base + 2});
    }
    require(winding::analyze_mesh(soup).boundary_edges == 12, "Private vertices must not be welded in topology diagnostics.");
    write(path, "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\nv 0 -1 0\nf 1 2 3\nf 1 2 4\nf 2 1 5\n");
    const auto nonmanifold = winding::analyze_mesh(winding::load_obj(path));
    require(nonmanifold.non_manifold_edges == 1 && nonmanifold.boundary_edges == 7 && nonmanifold.edges_used_once == 6,
            "Oriented multiplicity must count the non-manifold edge imbalance.");
    write(path, "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\nf 1 2 3\n");
    require(winding::analyze_mesh(winding::load_obj(path)).orientation_inconsistent_edges == 3,
            "Inconsistent orientation must be reported instead of repaired.");
    write(path, "v 0.123456789012345 0 0\nv 1 0 0\nv 2 0 0\nf 1 2 3\n");
    const auto precise = winding::load_obj(path);
    require(precise.vertices[0][0] == 0.123456789012345, "Loader must preserve double input coordinates.");
    require(winding::analyze_mesh(precise).degenerate_faces == 1, "Degenerate geometry must be reported.");

    const std::string vertices = "v 0 0 0\nv 1 0 0\nv 0 1 0\n";
    for (const auto& face : {"f 1 2 3 1\n", "f -1 2 3\n", "f 0 2 3\n", "f 1/1 2 3\n", "f 1 2 4\n"}) {
        write(path, vertices + face);
        rejected([&] { winding::load_obj(path); }, "mesh.obj:");
    }
    write(path, vertices + "vt 0 0\nf 1 2 3\n");
    rejected([&] { winding::load_obj(path); }, "unsupported OBJ record");
    write(path, "v nan 0 0\nf 1 1 1\n");
    rejected([&] { winding::load_obj(path); }, "finite coordinates");
    write(path, vertices);
    rejected([&] { winding::load_obj(path); }, "vertices and triangles");
    rejected([&] { winding::load_obj(directory / "absent.obj"); }, "Cannot open mesh");
}

void manifest_checks(const fs::path& root, const fs::path& directory) {
    Json valid;
    std::ifstream(root / "testcases/case.template.json") >> valid;
    valid["status"] = "ready";
    valid["mesh"] = "../../shared mesh.obj";
    valid["evaluation"]["surface_exclusion_distance"] = 0.001;
    const auto path = directory / "nested case/variant/case.json";
    write(path, valid.dump());
    const auto loaded = winding::load_case(path);
    require(loaded.mesh_path == fs::absolute(directory / "shared mesh.obj").lexically_normal(),
            "Mesh paths must resolve relative to the manifest, including parent references and spaces.");
    require(!loaded.expected_samples_path, "A null sample path must remain optional.");
    auto unicode = valid;
    unicode["mesh"] = "mesh \xe0\xb8\x97\xe0\xb8\x94\xe0\xb8\xaa\xe0\xb8\xad\xe0\xb8\x9a.obj";
    write(path, unicode.dump());
    require(winding::load_case(path).mesh_path.filename() == fs::path(u8"mesh \u0e17\u0e14\u0e2a\u0e2d\u0e1a.obj"),
            "Manifest asset paths must decode UTF-8 correctly on Windows.");

    auto bad_manifest = [&](Json changed, const char* needle) {
        write(path, changed.dump());
        rejected([&] { winding::load_case(path); }, needle);
    };
    auto changed = valid; changed["status"] = "draft"; bad_manifest(changed, "status");
    changed = valid; changed["schema_version"] = 2; bad_manifest(changed, "schema_version");
    changed = valid; changed["comparison"][0] = "unknown"; bad_manifest(changed, "comparison");
    changed = valid; changed["slice"]["resolution"][0] = 0; bad_manifest(changed, "slice.resolution");
    changed = valid; changed["slice"]["resolution"][0] = true; bad_manifest(changed, "slice.resolution");
    changed = valid; changed["slice"]["extent"][0] = -1; bad_manifest(changed, "slice.extent");
    changed = valid; changed["slice"]["axis_v"] = changed["slice"]["axis_u"]; bad_manifest(changed, "orthogonal");
    changed = valid; changed["ray_direction"] = {0, 0, 0}; bad_manifest(changed, "unit vector");
    changed = valid; changed["comparison"] = {"paper_robust", "ray_retry"}; changed["retry"] = nullptr;
    bad_manifest(changed, "retry");
    changed = valid; changed["retry"]["max_retries"] = 3; bad_manifest(changed, "retry.directions");
    changed = valid; changed["evaluation"]["surface_exclusion_distance"] = nullptr;
    bad_manifest(changed, "surface_exclusion_distance");
    write(path, valid.dump() + " trailing garbage");
    rejected([&] { winding::load_case(path); }, "parse error");

    const auto samples = directory / "samples.csv";
    write(samples, "x,y,z,w_expected\n0,0,0,0.375\n1,2,3,-0.125\n");
    const auto values = winding::load_expected_samples(samples);
    require(values.size() == 2 && values[0].winding == 0.375 && values[1].winding == -0.125,
            "Fractional and negative winding references must not be rounded or clamped.");
    write(samples, "x,y,z,w_expected\n0,,0,1\n");
    rejected([&] { winding::load_expected_samples(samples); }, "four finite");

    const winding::Slice slice{{10, 20, 30}, {1, 0, 0}, {0, 1, 0}, {4, 2}, {2, 2}};
    require(winding::slice_point(slice, 0, 0) == winding::Vec3{9, 19.5, 30}, "First pixel must sample its center.");
    require(winding::slice_point(slice, 1, 1) == winding::Vec3{11, 20.5, 30}, "Rows must increase along axis_v.");
    rejected([&] { winding::slice_point(slice, 2, 0); }, "out of range");
    auto overflowing = slice;
    overflowing.origin = {1.7e308, 0, 0};
    overflowing.extent = {1.7e308, 2};
    rejected([&] { winding::slice_point(overflowing, 1, 0); }, "overflow");
}

void repository_cases(const fs::path& root) {
    std::size_t manifests = 0, available = 0, deferred = 0;
    for (const auto& entry : fs::recursive_directory_iterator(root / "testcases")) {
        if (entry.path().filename() != "case.json") continue;
        ++manifests;
        const auto testcase = winding::load_case(entry.path());
        if (testcase.expected_samples_path) {
            require(!winding::load_expected_samples(*testcase.expected_samples_path).empty(), "Missing expected samples.");
        }
        if (!fs::exists(testcase.mesh_path)) {
            require(testcase.id.find("/scale-") != std::string::npos, "Missing mesh outside a documented scaling variant.");
            ++deferred;
            continue;
        }
        ++available;
        const auto mesh = winding::load_obj(testcase.mesh_path);
        const auto stats = winding::analyze_mesh(mesh);
        const auto metadata_path = entry.path().parent_path() / "generator.json";
        if (!fs::exists(metadata_path)) continue; // Hand-authored OBJ + JSON cases need no generator file.
        Json metadata;
        std::ifstream(metadata_path) >> metadata;
        const auto& expected = metadata.at("stats");
        require(mesh.vertices.size() == expected.at("vertices") && mesh.triangles.size() == expected.at("faces"), "Mesh size mismatch: " + testcase.id);
        require(stats.edges == expected.at("edges") && stats.boundary_edges == expected.at("boundary_edges_B"), "Edge metadata mismatch: " + testcase.id);
        require(stats.non_manifold_edges == expected.at("non_manifold_edges") &&
                stats.orientation_inconsistent_edges == expected.at("orientation_inconsistent_edges") &&
                stats.degenerate_faces == expected.at("degenerate_faces"), "Mesh diagnostics mismatch: " + testcase.id);
    }
    require(manifests > 0 && available > 0, "Repository testcase integration checks did not discover any inputs.");
    std::cout << "Repository cases: " << manifests << " manifests, " << available
              << " available mesh references, " << deferred << " documented scaling meshes deferred.\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 3, "Expected source root and fixture directory arguments.");
        mesh_checks(argv[2]);
        manifest_checks(argv[1], argv[2]);
        repository_cases(argv[1]);
        std::cout << "Testcase input checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
