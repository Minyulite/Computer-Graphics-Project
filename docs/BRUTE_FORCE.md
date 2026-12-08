# Checkpoint 5: Vulkan brute-force winding numbers

This is the first numerical algorithm. For each query point, the compute shader
sums the **signed solid angle of every triangle**, then divides by `4*pi`:

```text
w(q) = sum(solid_angle(triangle, q)) / (4*pi)
```

An outward-oriented closed shell has winding approximately 1 inside and 0
outside. Open meshes can produce fractional values; reversed orientation can
produce negative values, and overlapping shells can exceed 1. Values are kept
as calculated rather than clamped to a color range.

## Run the saved-sample check first

Run these commands from the repository root in PowerShell:

```powershell
cmake --preset windows-msvc
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --brute-force --case testcases/02-edge-vertex/case.json --compare-fp64
```

This uses the **1,000 saved sample positions**, not the 1920 x 1080 slice.
It reports raw error against the CSV's expected values and inside/outside
agreement using `w > classification_threshold`. Sample mode exits unsuccessfully
if any result is non-finite, mean absolute error exceeds `1e-4`, or agreement is
below 99.99%. Those are development checks; the final experiment also needs its
agreed near-surface exclusion and deliberately aligned difficult-ray queries.

The input inspection still prints the manifest's declared comparison and full
slice dimensions. The later `Brute-force saved samples` or `Brute-force slice`
line identifies what this command actually computes.

## Export a small slice

Start with a smaller explicit resolution, preserving the manifest's physical
extent, origin, and slice axes:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --brute-force --case testcases/02-edge-vertex/case.json --slice --resolution 64 36 --compare-fp64 --output results/winding-slice.csv
```

The CSV contains `x,y,z,w,w_fp64`, in row-major order: columns vary fastest.
Without `--compare-fp64`, it contains `x,y,z,w`. Coordinates are the effective
FP32-rounded query coordinates. Non-finite results remain visible as `nan`;
they are counted in the terminal report. The parent output directory must exist.
The export is numerical data; it is not the testcase loader's
`x,y,z,w_expected` reference format.

`--slice` without `--resolution` evaluates the entire manifest resolution.
At 1920 x 1080, the octahedron requires **16,986,931,200 triangle/query
evaluations**. The implementation batches this work but still performs all of
it. Full-resolution runs, especially FP64, can take substantial time. This
checkpoint exports numerical data. [Checkpoint 6](HEATMAP.md) adds a window
that displays those values as a heatmap.

| Option | Meaning |
| --- | --- |
| `--brute-force --case PATH` | Compute saved CSV sample positions and check expected values |
| `--slice` | Compute slice pixel centers instead of saved samples |
| `--resolution W H` | Override slice resolution; requires `--slice` |
| `--precision fp32` | FP32 arithmetic and compensated summation; default |
| `--precision fp64` | FP64 arithmetic; requires the enabled `shaderFloat64` feature |
| `--compare-fp64` | Run both modes and report their raw differences; requires primary FP32 |
| `--output PATH` | Write computed values as CSV |

Choose one execution mode: brute force, compute check, or gradient window.
All existing device and validation options still apply.
The separate `--heatmap` mode and its window options are documented in
[checkpoint 6](HEATMAP.md).

## How the calculation runs

1. Load the same mesh and manifest as checkpoint 2. Generate slice positions
   on the CPU in double precision when requested, or use the CSV positions.
2. Round vertices and queries to FP32, pack them into 16-byte records, upload
   them through staging memory, and initialize output padding with a sentinel.
3. Default to **2,048 queries x 128 faces** at a time (checkpoint 15). Each query has one
   invocation, in workgroups of 64. Partial groups check their bounds.
4. Accumulate solid angles with Kahan compensation. Both the sum and correction
   survive face-tile boundaries; divide by `4*pi` only after the last face.
5. Copy results to host-visible memory, invalidate it when non-coherent, and
   verify that padding beyond the requested query count was untouched.

Every dispatch has bounded arithmetic. Checkpoint 15 groups up to 64 command
records per submission and reuses a cached evaluator/workspace in live windows
and benchmarks. Standalone calls still construct an evaluator once per call.
The CPU waits between submissions and retains cancellation points. See
[performance measurement](PERFORMANCE.md) for current scheduling and timings.
Synchronization2 barriers cover uploads, successive sum updates, and readback.

The solid-angle formula uses normalized query-to-vertex directions:

```text
omega = 2 * atan2(dot(a, cross(b,c)), 1 + dot(a,b) + dot(b,c) + dot(c,a))
```

Lengths are computed after scaling by the largest component, reducing norm
overflow/underflow. FP32 rounding still affects the calculation. Kahan steps
use GLSL `precise` to preserve their operation dependencies.

## FP64 reference and numerical limits

Both modes start with **identical FP32-rounded vertices and query points**.
FP64 promotes those inputs and evaluates the formula in double precision. This
compares arithmetic methods on the same effective geometry. It does not measure
the error introduced by storing the original OBJ coordinates in FP32.

GLSL's trigonometric `atan` overloads accept float types, so the FP64 variant
uses a double-precision implementation: reduce the magnitude ratio to `[0,1]`,
apply the half-angle identity twice, evaluate 17 terms of the alternating atan
series, and reconstruct the quadrant. It is checked against independent C++
`std::atan2` calculations in GPU integration tests. It is a numerical reference,
not exact arithmetic or a proof of all near-surface cases.

Coincident query/vertex directions and exact zero-numerator cases with a
nonpositive denominator are marked `NaN`. This is a limited ambiguity check,
**not a complete point-to-triangle distance test**. Other surface or nearly
surface queries can still have finite but unstable values. The manifest's
`surface_exclusion_distance` is reported but not applied in this checkpoint.
Checkpoint 13's separate [`--evaluate` command](EVALUATION.md) applies a shared
Vulkan distance mask and explicit numerical gates to the manifest's method pair.
FP32/FP64 comparisons report their finite-pair count and retain non-finite
pairs as failed classifications. They do not silently discard samples or
serve as the final accuracy certification.

Saved CSV values are compared after query rounding; closed analytic labels
should remain valid away from the surface. Fractional references for open
meshes must be validated for the same effective geometry before being used as
final ground truth. The analytic open-mesh tests provide the initial check.

## Timing and verification

GPU timestamp pairs measure upload/initialization, each compute batch, and
download separately. The compute report sums **every batch**, without replacing
work with cached values. Job wall time also includes packing, allocation,
pipeline creation, command submission, CPU waits, and result unpacking. It
excludes loading the testcase, query generation, CSV export, object teardown,
and window presentation. These are cold correctness runs with CPU gaps between
batches, not steady frame timings or the final throughput benchmark. Validation
and other GPU activity can affect timings.

Enable the optional real-GPU checks with:

```powershell
cmake --preset windows-msvc -DWINDING_ENABLE_GPU_TESTS=ON
cmake --build --preset debug
ctest --preset debug
```

The brute-force test exercises an octant triangle (`w=1/8`), reversed winding,
closed/open tetrahedra, duplicated shells (`w=2`), unwelded geometry, random
triangle soups against an independent unnormalized CPU formula, query/face
batch boundaries, partial groups, exact-surface diagnostics, and invalid inputs.
Both precision modes run when FP64 is available. The CPU oracle is test-only;
all production winding calculations and reported GPU timings use Vulkan.

Verified on 2026-12-07 on the RTX 3050 Ti Laptop GPU: Debug and Release builds
and all 10 enabled CTests passed with zero validation errors/warnings. Saved
samples in the three primary cases passed (240, 1,000, and 240 queries). Their
FP32 mean errors were about `2.65e-8`, `1.38e-8`, and `2.65e-8`, with 100%
classification agreement. A 64 x 36 octahedron export matched analytic values
and exact FP32 query coordinates; a 32 x 18 small-hole export contained finite
fractional and negative values. Both SPIR-V variants passed `spirv-val`.
Invalid CLI combinations were rejected. These checks do not establish the
full-resolution performance target or settle the pending testcase concerns.

## Source map

| File | Responsibility |
| --- | --- |
| `shaders/brute_force/winding.comp` | Signed solid angles, both precision variants, compensated accumulation |
| `src/algorithms/brute_force/brute_force.hpp` / `.cpp` | Packing, Vulkan buffers/pipeline, bounded dispatches, timestamps, readback, guards |
| `src/app/brute_force_run.hpp` / `.cpp` | Sample/slice selection, numerical reports, CSV export |
| `src/app/main.cpp` | CLI validation and executable-relative shader lookup |
| `src/vulkan/buffer.hpp` / `.cpp` | Shared upload mapping/flush and readback invalidation |
| `tests/brute_force_gpu_tests.cpp` | Analytic examples and independent numerical oracle |

References: [GLSL built-in function types](https://docs.vulkan.org/glsl/latest/chapters/builtinfunctions.html),
[Vulkan timestamp semantics](https://docs.vulkan.org/refpages/latest/refpages/source/vkCmdWriteTimestamp2.html).
