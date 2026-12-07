# Checkpoint 10: FP32 boundary-cone stability

Checkpoint 10 fixes the large finite cone errors found in checkpoint 9. It
keeps the same FP32 winding method, ray direction, mesh connectivity, query
positions, and boundary workload. The exact ray/vertex singularity in the
unwelded testcase remains explicitly invalid. The paper's original robustness
correction and our bounded ray retries are still later work.

Subsequent update: [checkpoint 11](PAPER_ROBUST.md) implements the local correction
in a separate `paper_robust` mode and resolves the original singular query there.
The `paper_base` behavior and checkpoint 10 measurements below remain unchanged.

## What went wrong

The direct unit-vector solid-angle formula uses:

```text
N = a . (b x c)
D = 1 + a.b + b.c + c.a
angle = 2 * atan2(N, D)
```

For cone triangles with endpoints almost opposite the apex direction, the
terms in `D` almost cancel. FP32 then loses much of the denominator's precision.
Compensated accumulation cannot restore bits already lost in each solid angle.
There was a second issue: reversing an edge changed the order of denominator
additions, so the two orientations could produce different magnitudes instead
of cancelling. On one actual unwelded query, a CPU FP32 diagnostic found a
reverse-edge pair with an angle residue about `0.0334` radians.

The paper's reference implementation evaluates geometry/winding in double
precision while using single-precision Embree ray casting; see
[Section 5](https://research-explorer.ista.ac.at/download/22241/22249#page=4).
Our FP32 port therefore needs its own numerical validation. The following
algebraic rearrangement is an implementation choice for this port, not the
paper's local ray-intersection correction.

## The revised calculation

Use scaled, unnormalized vectors: `a` points behind the ray, and `b,c` point
from the query to the boundary edge endpoints. Positive scaling of each vector
does not change its solid angle. Define:

```text
A = length(a), B = length(b), C = length(c)
p = a x b
s = a x c
U = A*B + a.b
V = A*C + a.c

D = U*V + p.s
N = a . (p x s) / A
angle = 2 * atan2(N, D)
```

Both `N` and `D` are `A` times their counterparts in the unnormalized
Van Oosterom-Strackee formula. Thus the angle is unchanged in exact arithmetic.
When `a.b < 0`, evaluate the same `U` through the identity:

```text
U = dot(p,p) / (A*B - a.b)
```

This avoids subtracting nearly equal values; use the equivalent identity for
`V` when `a.c < 0`. Cross products use explicit FMA product residuals to reduce
error for nearly parallel directions. A deterministic endpoint order makes
reverse edges use identical arithmetic, with the final orientation applied as
a sign. Every indexed boundary record is still evaluated: this is not vertex
welding, geometric edge cancellation, or workload reduction.

The existing compensated sum carries across edge tiles. No FP64 shader feature
is added; the generated module's capabilities are `Shader` and `RayQueryKHR`.
The independent FP64 brute-force reference and ray traversal are unchanged.

## Before and after

Raw comparisons with Vulkan FP64 on the identical effective inputs:

| Input | Queries | Checkpoint 9 MAE | Checkpoint 10 MAE | Checkpoint 9 max finite error | Checkpoint 10 max finite error |
| --- | ---: | ---: | ---: | ---: | ---: |
| Unwelded primary, saved samples | 240 | `5.085e-5` | `2.167e-8` | `0.003735` | `1.788e-7` |
| Shrunken soup 0.7, 32 x 18 slice | 576 | `1.478e-4` | `7.213e-8` | `0.003505` | `5.743e-7` |
| Small hole, 32 x 18 slice | 576 | `3.123e-6` | `8.014e-9` | `0.0001655` | `9.973e-8` |

The unwelded MAEs use **239 finite pairs**, with one NaN still counted as a
failed classification. Classification remains `99.5833%`, so its saved-sample
command continues to return failure. Neither finite-pair accuracy nor passing
regression tests establishes the final project accuracy target.

The singular sample has effective coordinates approximately `(4.8,0,0)` and
`paper_flags=12`: bit 4 marks a singular cone and bit 8 marks a near-edge hit.
Its independent surface reference is 1. Assigning zero to that cone would
conceal a failure. This query needs the next robustness work.

The other two slices have all 576 finite pairs and 100% raw classification
agreement. Input coordinates, front/back counts, near-edge counts, and FP64
reference values were checked to be unchanged from checkpoint 9 in all three
exports. No points were displaced, rays rotated, or datasets regenerated.
This checkpoint did not apply distance-based near-surface exclusion. Checkpoint
13 now supplies it in the separate [`--evaluate` command](EVALUATION.md).

## Reproduce the checks

From the repository root in PowerShell, after closing the app before rebuilding:

```powershell
cmake --preset windows-msvc -DWINDING_ENABLE_GPU_TESTS=ON
cmake --build --preset debug
ctest --preset debug -R paper_precision_gpu --output-on-failure
.\build\msvc\bin\Debug\winding_lab.exe --paper-base --case testcases/03-high-boundary/variants/soup-shrink-0.7/case.json --slice --resolution 32 18 --compare-fp64 --output results/paper-stability.csv
```

To inspect the remaining singularity:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --paper-base --case testcases/03-high-boundary/case.json --compare-fp64 --output results/paper-singularity.csv
```

That second command is expected to exit with `Saved-sample validation failed`;
the exported CSV preserves the invalid result. See the
[checkpoint 9 instructions](PAPER_BASE.md) for all diagnostic flags and views.
An error heatmap and the 3D mesh/slice-plane view are not implemented yet.

## Verification

The new `paper_precision_gpu` test uses an independent test-only CPU surface
oracle: double unnormalized determinants and `std::atan2`, not the cone identity
being tested. It checks thin cones, three axial/oblique directions, three scene
scales, reversed orientation, positive/negative/non-unit rays, tiled queries,
all 239 finite unwelded samples, the explicit remaining singularity, and eight
shrunken-soup queries including the two largest previous errors. The boundary
workload must remain 57,600 records. The shader from the checkpoint 9 snapshot
fails this new test on the first thin fixture (`0.231185` versus approximately
zero); the revised shader passes.

Verified on 2026-12-07 on the RTX 3050 Ti Laptop GPU with MSVC 19.42 and Vulkan
SDK 1.4.357: standard Debug and Release builds and all 24 enabled CTests passed
with zero Vulkan validation errors/warnings. The revised SPIR-V passed
`spirv-val --target-env vulkan1.3`. Build and handoff state are recorded in
[PROGRESS.md](PROGRESS.md).
Local before/after CSVs and logs are under ignored `results/checkpoint10/`.
A source snapshot taken before the changes is at
`results/checkpoint10/checkpoint9-source/`, with a manifest and tracked diff,
because checkpoint 9 was awaiting commit-title approval when this work began.
That local snapshot is for development history, not a required build input.

Checkpoint 11's correction and [checkpoint 12's retries](RAY_RETRY.md) reuse this
stable numerical foundation. Warm-run throughput and GPU
memory/performance targets still need separate measurements; improved accuracy
is not a speedup claim.
