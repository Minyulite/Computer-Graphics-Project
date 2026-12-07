# Checkpoint 9: the paper's base winding formulation

This checkpoint computes winding numbers using Vulkan ray queries and a
boundary-cone sum. The mode is named **`paper_base` (uncorrected)**. It is an
intermediate implementation with no local correction. The corrected mode is
available separately in [checkpoint 11](PAPER_ROBUST.md), and bounded ray retries
in [checkpoint 12](RAY_RETRY.md). Do not present `paper_base` as the `paper_robust` baseline.

[Checkpoint 10](NUMERICAL_STABILITY.md) subsequently fixes the large finite
FP32 cone errors reported below. The measurements in this page's table are
the original checkpoint 9 results; the linked page gives the updated results
and the exact singularity that remains in `paper_base`. Checkpoint 11 resolves
that query in the separate `paper_robust` mode.

## Run it

From the repository root in PowerShell, using the usual executable path:

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --paper-base --case testcases/02-edge-vertex/case.json --compare-fp64
```

This evaluates the 1,000 saved samples, rather than all slice pixels. It prints
boundary counts, separate setup/build timings, ray warning counts, winding
values' range, and raw numerical comparisons. All winding evaluations,
including the optional FP64 brute-force reference, run on Vulkan.

For paired slice images, the left panel is **PAPER** and the right is **FP64**:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method paper_base --case testcases/02-edge-vertex/case.json --resolution 64 36 --compare-fp64
```

To move the slice with the existing slider:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method paper_base --interactive --case testcases/02-edge-vertex/case.json --resolution 64 36
```

Drag the bottom slider, use arrow keys, or press R/Home to reset; Escape closes.
The static BLAS/TLAS, vertex/index data, oriented boundary, and compute pipeline
are cached across accepted slice updates. Superseded evaluations are cancelled
between bounded submissions. The last completed field stays visible while the
new one runs. Initialization itself is synchronous. Live FP64 comparison remains
a separate static operation.

The default `--heatmap` still uses brute force. `--method` is a heatmap option;
use `--paper-base` for terminal evaluation. The base method uses FP32 arithmetic;
`--precision fp64` is only a brute-force mode.

## What the shader computes

The base formula follows equations 5 and 6 of
[Xie, Hafner, and Wojtan's paper](https://doi.org/10.1145/3811339):

```text
w_M(q) = signed_crossings(M, q, r) - w_boundary_cone(q, r)
signed_crossings = back-facing hits - front-facing hits
```

CPU preprocessing accumulates signed uses of each indexed edge. Opposite uses
cancel; remaining directed edges retain multiplicity. Vertex IDs and triangle
orientation are preserved, including unwelded and non-manifold inputs.

For each query, the shader traces every non-opaque triangle candidate without
confirming it. The cone apex lies directly behind the query along `-r`.
Closing triangles reverse each remaining mesh boundary edge. Their signed solid
angles, divided by `4*pi`, are subtracted from the crossing count. A closed,
consistently oriented mesh has no boundary-cone work.

Geometry, queries, and directions use their effective FP32 coordinates. The
optional FP64 brute-force reference promotes those same vertices and queries.
Changing resolution preserves the manifest's physical slice extent. There is
no input welding, query displacement, implicit ray rotation, correction, retry,
or fallback in this mode.

Cone sums use compensated FP32 accumulation across bounded edge tiles. This
reduces summation error, but cannot repair an inaccurate individual solid angle
or an incorrect/missing ray intersection. Small cone triangles near a singular
configuration remain a numerical concern on large boundaries.

## Export and interpret failures

The existing `results` directory can hold generated files:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --paper-base --case testcases/02-edge-vertex/case.json --slice --resolution 64 36 --compare-fp64 --output results/paper-base.csv
```

The CSV keeps `x,y,z,w`, optional `w_fp64`, and adds
`paper_flags,back_hits,front_hits,near_edge_hits`. Flags combine as bits:

| Value | Meaning | Returned winding |
| --- | --- | --- |
| 1 | An additional candidate exceeded the traversal cap | NaN |
| 2 | Unexpected non-triangle candidate | NaN |
| 4 | Non-finite or singular cone calculation | NaN |
| 8 | Observed hit has `min(u,v,1-u-v) <= epsilon` | Raw value retained |
| 16 | Observed hit has ray parameter `t=0` | NaN |

The default candidate cap is 65,536. Exactly that many hits is permitted when
traversal completes; an additional candidate marks truncation. Rays start at
`t_min=0`, unlike checkpoint 8's diagnostic interval. Epsilon comes from the
manifest's retry settings when present, otherwise `1e-5`; this reads only the
warning threshold and does not enable retries.

**Flags are diagnostics, not a certificate of accuracy.** Entirely omitted
intersections cannot report barycentrics; near-singular cone computations can
also have substantial finite error without a flag. Magenta marks non-finite
heatmap samples. Display colors clip finite values to `[0,1]`, while CSV and
numerical comparisons preserve values outside that interval.

Saved-sample checks fail on any non-finite pair or an exceeded raw error gate.
Slice comparisons are diagnostic: a successful exit does not certify their
accuracy. Near-surface distance exclusion is not implemented; all reported
comparisons are raw and include every query in classification agreement.
Image similarity alone does not establish numerical agreement.

## Verification and measured limits

On 2026-12-07, Debug and Release builds used the standard `build/msvc` folder
on the RTX 3050 Ti Laptop GPU. All 23 enabled tests passed in both configurations,
with zero Vulkan validation errors/warnings. Paper-base and heatmap SPIR-V
validation also passed. The new
checks cover oriented boundary multiplicity/cancellation; analytic fractional,
open/closed, reversed and duplicate triangles; unwelded and seeded random
soups; independent test-only CPU double `atan2` references; partial workgroups,
tiled cone carry, guard words, cancellation/reuse, explicit truncation and
singularity; saved octahedron samples; and static/live window integration.

Additional case runs measured these raw comparisons with Vulkan FP64 brute
force on identical effective inputs:

| Input | Queries | Finite results | MAE on finite pairs | Largest finite error | Classification agreement |
| --- | ---: | ---: | ---: | ---: | ---: |
| `01-typical`, saved samples | 240 | 240 | `3.81e-17` | `2.22e-16` | 100% |
| `02-edge-vertex`, saved samples | 1,000 | 1,000 | `2.39e-17` | `2.22e-16` | 100% |
| `03-high-boundary`, saved samples | 240 | 239 | `5.085e-5` | `0.003735` | 99.5833% |
| `01-typical/variants/small-hole`, 32 x 18 slice | 576 | 576 | `3.123e-6` | `0.0001655` | 100% |
| `03-high-boundary/variants/soup-shrink-0.7`, 32 x 18 slice | 576 | 576 | `1.478e-4` | `0.003505` | 100% |

The high-boundary saved-sample command correctly exited with failure and still
wrote its requested CSV. Its non-finite sample had a singular-cone flag. The
shrunken soup exceeded the proposal's `1e-4` MAE target despite reporting no
flags. These are known limitations of this intermediate implementation, not
passing experiment results. Changing connectivity alone must preserve winding
mathematically, but the base method currently fails that numerical expectation
on the large unwelded mesh. Do not alter the testcase to conceal the failure.

Setup wall time includes boundary extraction, shader/pipeline creation,
geometry/edge uploads, and AS builds. Evaluation wall time excludes that cached
setup; reported GPU evaluation time sums ray traversal and cone work over all
batches. Upload/initialization and download have separate GPU timestamps. CPU
preprocessing and the test-only CPU oracle are not timed winding methods.

Conservative work limits and a CPU fence wait per tile prioritize verification
and cancellation. They are not a final benchmark design. No warm-run speedup,
1080p frame-time target, or 256 MiB overhead limit is established. Geometry,
AS, boundary, query, result, staging, and display allocations all need accounting
in the later experiment harness.

## Source map and next checkpoint

| File | Responsibility |
| --- | --- |
| `src/mesh/boundary.hpp` / `.cpp` | Indexed oriented boundary with multiplicity |
| `src/algorithms/paper_base/paper_base.hpp` / `.cpp` | Persistent scene, boundary upload, compute pipeline, bounded evaluation, diagnostics/readback |
| `shaders/paper_base/winding.comp` | All-hit signed crossings and tiled cone sum |
| `shaders/common/solid_angle_fp32.glsl` | Scaled FP32 cone vectors and stable solid angles (updated in checkpoint 10) |
| `src/app/brute_force_run.hpp` / `.cpp` | Shared `run_winding` runner, comparisons, CSV |
| `src/app/heatmap_run.cpp` | Method selection and live evaluator lifetime |
| `tests/boundary_tests.cpp`, `tests/paper_base_gpu_tests.cpp` | CPU boundary checks and independent GPU numerical checks |

The finite cone fix is in [checkpoint 10](NUMERICAL_STABILITY.md), and the local
robustness port is in [checkpoint 11](PAPER_ROBUST.md). Bounded ray retries are
implemented in [checkpoint 12](RAY_RETRY.md); final evaluation remains pending.
