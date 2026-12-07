# Checkpoint 8: acceleration structures and all-hit ray queries

The application now builds a triangle acceleration structure on Vulkan and
uses a compute shader to inspect ray intersections. This is the intersection
foundation for the paper's algorithm. [Checkpoint 9](PAPER_BASE.md) adds the
boundary contribution and uncorrected winding heatmaps; [checkpoint 11](PAPER_ROBUST.md)
adds the local robustness port, and [checkpoint 12](RAY_RETRY.md) adds bounded
retries. This page describes
the raw intersection diagnostic.

## Run the analytic self-check

From the repository root in PowerShell:

```powershell
cmake --build --preset release
.\build\msvc\bin\Release\winding_lab.exe --ray-query-check --validation
```

The fixture contains eight parallel triangles and 137 rays. It checks forward
and reverse crossings, misses, finite ray intervals, and starts between layers.
The output includes front/back counts, nearest hit distance/primitive, AS build
times, traversal times, and requested buffer sizes. Expect:

```text
Ray 0: 8 hits (front 0, back 8), near-edge 0, nearest t 1, primitive 0
Ray 1: 8 hits (front 8, back 0), near-edge 0, nearest t 2, primitive 7
...
Ray-query self-check PASSED: analytic counts, facing, intervals, and barycentrics match; output guards intact.
Shutdown complete. Validation errors: 0, warnings: 0
```

`--validation` explicitly enables Khronos and synchronization validation in
Release. Device selection options still apply. This mode is exclusive with
the compute-check, gradient, brute-force, and heatmap execution modes.

## Inspect a testcase's intersections

```powershell
.\build\msvc\bin\Release\winding_lab.exe --ray-query-check --case testcases/02-edge-vertex/case.json --validation
```

This loads the existing OBJ/JSON, builds its acceleration structure, and shoots
32 rays from an **8 x 4 grid over the same physical slice extent**, using the
manifest's ray direction. It does not evaluate the full 1920 x 1080 grid or the
saved expected winding samples. The initial input report still describes the
manifest's full slice and intended research comparison.

These case results are **raw intersection diagnostics**. The application checks
their counters, ranges, and output guards, but does not certify them against a
case-specific intersection oracle. A reported near-edge candidate means at
least one barycentric coordinate is at or below the warning threshold. It
does not prove a winding error or a benefit from retries. Entirely omitted hits
cannot warn through barycentrics.

## What is built

The scene owns one bottom-level acceleration structure (BLAS) for the mesh and
one top-level acceleration structure (TLAS) containing an identity instance.
Vertices are rounded to the same FP32 coordinates used by brute force; indices,
orientation, and duplicate geometry are preserved. No welding or reorientation
is performed. The build uses `R32G32B32_SFLOAT` positions in 16-byte records and
32-bit triangle indices. The vertex format and device limits are checked.

Buffers used through device addresses request both the appropriate buffer
usage and device-address memory allocation flags. AS storage is owned with its
handle. Scratch addresses are aligned explicitly to the device's requirement,
with extra allocation space for alignment. The same scratch buffer is reused
after the BLAS submission completes. The TLAS is destroyed before its BLAS.

GPU submissions upload geometry, build the BLAS, then build the TLAS. Barriers
cover transfer writes to AS input reads, BLAS writes and scratch reuse before
TLAS construction, and completed AS writes before compute traversal. Fences
complete each submission. Staging, instance, and scratch buffers are released
after the builds. Since checkpoint 9 the scene retains its vertex/index buffers
for shader access, alongside the BLAS/TLAS, for repeated evaluations. Retained
geometry bytes are reported separately from AS storage and temporary buffers.

The implementation dynamically loads the required KHR device entry points.
It uses the already-enabled `accelerationStructure`, `bufferDeviceAddress`, and
`rayQuery` features, without adding a ray-tracing shader pipeline.

## All-hit traversal and the returned data

The compute shader forces non-opaque triangle candidates and iterates
`rayQueryProceedEXT`. It deliberately does **not** confirm candidates, which
keeps the original ray interval available for later crossings. It does not use
terminate-on-first-hit or face culling. Geometry also requests the
no-duplicate-any-hit invocation flag. Candidate visitation order is not used to
select the nearest hit: the shader compares returned `t` values explicitly.

Each ray returns:

| Field | Meaning |
| --- | --- |
| `intersections` | Number of observed triangle candidates |
| `front_faces`, `back_faces` | Counts using the hardware facing result |
| `near_edge` | Candidates with `min(u,v,1-u-v) <= epsilon` |
| `nearest_t`, `nearest_u`, `nearest_v` | Nearest observed hit parameter and barycentrics |
| `minimum_barycentric` | Smallest barycentric coordinate over all observed hits |
| `nearest_primitive` | Original triangle index; `UINT32_MAX` for a miss |
| `flags` | Bit 0: candidate limit exceeded; bit 1: unexpected candidate type |

The default barycentric epsilon is `1e-5`. Misses have positive-infinite `t`
and NaN nearest barycentrics. Both ray origins and directions are rounded to
FP32. Directions are not normalized implicitly: `t` is a ray parameter, equal
to distance only for a unit direction. Intervals require finite
`0 <= t_min < t_max`. The case diagnostic uses `t_min=1e-4` and an endpoint
beyond the mesh's bounding sphere; this is not yet the final winding query's
surface convention.

The default candidate limit is 65,536 per ray. Reaching an additional candidate
sets the partial-result flag and stops that ray. An exact-budget complete
traversal is not flagged. Flagged counts must not be treated as complete; the
CLI returns failure if any ray is flagged. Query batches adapt to mesh size and
the candidate cap, with at most 64 rays by default and a nominal budget of
262,144 candidate visits per dispatch. This bounds candidate processing, not
all internal BVH work or a guaranteed GPU execution time.

An integer signed-crossing sum alone is insufficient for generalized winding
on open meshes. Use checkpoint 9's `--paper-base` to include boundary cones.
There is no winding correction, retry, or fallback policy in this diagnostic.

## Timing and verification

Build upload, BLAS construction, TLAS construction, query upload/initialization,
compute traversal, and download have separate GPU timestamp measurements.
Trace compute time sums every query batch. Scene/trace wall times include CPU
setup and fence waits, but exclude teardown and testcase loading. AS and
temporary byte counts are requested buffer sizes, not exact driver allocation
or VRAM accounting. These cold diagnostics do not establish a winding speedup
or the full-resolution frame-time target.

The existing GPU test switch enables three more CTests: `ray_query_gpu`,
`ray_query_self_check`, and `ray_query_case`. The GPU fixture checks known
counts and barycentrics, orientation reversal, interval clipping, non-unit
directions, several workgroup sizes, scene reuse, unwelded and degenerate
geometry, candidate-limit reporting, and invalid inputs. Random interior-hit
queries are compared with a separate test-only double-precision Moller-Trumbore
oracle on identical effective FP32 inputs. Its fixture avoids nearly edge-bound
hits; this is not a filter applied to final experiment metrics.

Verified on 2026-12-07 on the RTX 3050 Ti Laptop GPU: all 18 enabled tests passed
in Release (`build/msvc`) and Debug (`build/slider-msvc`) with zero validation
errors/warnings. All three primary testcase diagnostics ran successfully, and
the ray-query SPIR-V passed `spirv-val --target-env vulkan1.3`. The existing
Debug viewer was initially left running. After it exited, the usual Debug
preset was rebuilt and its analytic ray-query self-check also passed. Both
normal build paths now provide the new mode.

## Source map

| File | Responsibility |
| --- | --- |
| `src/algorithms/ray_query/ray_scene.hpp` / `.cpp` | Immutable BLAS/TLAS ownership, GPU builds, all-hit query pipeline, readback and guards |
| `shaders/ray_query/intersections.comp` | Candidate traversal, facing/barycentric counts, nearest-hit selection, partial-result flag |
| `src/vulkan/buffer.hpp` / `.cpp` | Device-address allocation flags and guarded address queries |
| `src/vulkan/submission.hpp` / `.cpp` | Owned synchronous command submission, fences, timestamps and barriers |
| `src/app/ray_query_check.hpp` / `.cpp` | Analytic self-check and raw testcase diagnostics |
| `tests/ray_query_gpu_tests.cpp` | Analytic and independent intersection tests |

Implementation references: [AS builds and synchronization](https://docs.vulkan.org/spec/latest/chapters/accelstructures.html),
[scratch alignment](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceAccelerationStructurePropertiesKHR.html),
[triangle input format](https://docs.vulkan.org/refpages/latest/refpages/source/VkAccelerationStructureGeometryTrianglesDataKHR.html),
[ray traversal and candidate behavior](https://docs.vulkan.org/spec/latest/chapters/raytraversal.html),
[GLSL ray-query builtins](https://github.khronos.org/Vulkan-Site/glslext/latest/glslext/ext/GLSL_EXT_ray_query.html).
