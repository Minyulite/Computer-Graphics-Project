# Checkpoint 2: testcase inputs

## Build and inspect a case

From the repository root in PowerShell:

```powershell
cmake --preset windows-msvc
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --case testcases/02-edge-vertex/case.json
ctest --preset debug
```

The report includes mesh size, bounds, edge statistics, oriented boundary ratio,
orientation inconsistencies, degenerate triangles, slice resolution, first pixel
center, and the number of loaded reference samples. Vulkan startup and its
capability report still run after input inspection. Bad inputs fail before
creating the Vulkan instance.

Inspect a variant with the same command:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --case testcases/02-edge-vertex/variants/offset-1e-05/case.json
.\build\msvc\bin\Debug\winding_lab.exe --case testcases/03-high-boundary/variants/soup-shrink-0.9/case.json
```

The command-line manifest path is relative to the terminal's current directory,
or may be absolute. Asset paths inside the manifest are relative to that
manifest's directory. Parent references such as `../../mesh.obj` are preserved
and resolved correctly. UTF-8 asset filenames in JSON are decoded explicitly.

## Input contract and validation

The [existing testcase contract](../testcases/README.md) is unchanged:

- Require schema version 1 and `status: ready`. Reject unresolved drafts.
- Require two distinct known comparison methods and valid relative asset paths.
- Validate finite slice values, positive extents, positive 32-bit resolutions,
  orthogonal unit basis vectors, and unit ray directions. Unit length and
  orthogonality tolerate `1e-6` serialization error; vectors are not normalized.
- Require retry settings when `ray_retry` is selected. Validate epsilon in
  `[0, 1]`, a non-negative retry count, enough alternative unit directions, and
  the `brute_force` fallback. Zero retries is allowed for experiments.
- Validate FP64 reference metadata, a finite non-negative surface-exclusion
  distance, a finite classification threshold, and an optional reference path.
- Read the documented OBJ subset: comments, `v x y z`, and triangle `f i j k`
  records with positive one-based indices. Reject unsupported records, extra
  attributes, polygons, negative/zero indices, and references outside the mesh.
- Preserve vertex/face order, coordinate values, duplicate positions, face
  orientation, and connectivity. No welding, triangulation, hole repair, or
  automatic mesh scaling takes place.
- If supplied, read CSV references with header `x,y,z,w_expected`. Preserve
  fractional and negative expected winding values; do not clamp or round them.

Coordinates are held as doubles during CPU inspection. The eventual FP32 GPU
upload and reference evaluation must use the same effective rounded coordinates.
The printed CPU pixel center is a diagnostic, not a bitwise FP32 shader reference.

The topology report uses oriented edge-use imbalance, not just edges with one
incident triangle. It therefore preserves the intended distinction between a
closed indexed mesh and an unwelded zero-gap soup. Degenerate faces and
orientation inconsistencies are reported, not repaired. Signed volume is only
a diagnostic, especially for open or overlapping geometry.

A missing mesh is an error, including for a scaling variant. The message points
to `python tools/generate_testcases/generate.py --parts scaling` for those
deliberately untracked large meshes. `expected_samples: null` is accepted and
reported; it does not establish numerical correctness.

## Source files

| File | Responsibility |
| --- | --- |
| `src/app/testcase.hpp` / `.cpp` | Parse typed testcase settings, resolve paths, read CSV samples, generate CPU pixel-center diagnostics, and print input reports |
| `src/mesh/mesh.hpp` / `.cpp` | Load the restricted triangle OBJ format and compute topology/bounds diagnostics |
| `src/app/main.cpp` | Accept `--case`, inspect inputs, then perform Vulkan startup |
| `tests/testcase_input_tests.cpp` | Check preservation, rejected inputs, non-manifold multiplicities, relative paths, sampling, and committed testcase metadata |
| `third_party/nlohmann/` | Unmodified, hash-verified nlohmann/json v3.12.0 and its MIT license |

The JSON library is vendored so the build needs no new package-manager setup or
network access. Its types are private to the loader implementation.

## Verification and boundaries

Verified on 2026-12-07: Debug and Release builds and both CTest checks passed.
The integration check covered 24 manifests and 20 available mesh references;
four intentionally untracked scaling meshes were deferred. Nine input CLI
scenarios covered the three families, a shared-mesh variant, optional references,
missing arguments/files, drafts, and missing scaling geometry. Valid cases were
also launched from outside the repository root. A Release run with validation
enabled reported zero Vulkan validation errors and warnings.

The integration test discovers every `case.json`, loads available meshes and
sample files, and checks topology against `generator.json`. Documented missing
scaling meshes are reported as deferred by this test, rather than silently
generated. Loader error paths are exercised using small fixtures under the
ignored build directory. No committed testcase inputs are modified.

This checkpoint does not calculate winding numbers, apply near-surface error
exclusions, draw heatmaps, or submit compute work. The reference CSV files have
been parsed, not newly established as ground truth. The concerns in
[testcase review notes](../testcases/REVIEW_NOTES.md) remain pending before final
evaluation. [Checkpoint 3](COMPUTE.md) runs a simple compute shader and verifies
GPU buffer readback before adding winding-number math.
