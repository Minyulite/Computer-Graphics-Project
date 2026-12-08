# Checkpoint 11: local paper robustness correction

`paper_robust` is the FP32 Vulkan port of the paper's local auxiliary-mesh
correction, with bounded patch storage and direct GPU fallback. `paper_base`
remains available as the uncorrected diagnostic. The proposed `ray_retry`
research variant is implemented separately in [checkpoint 12](RAY_RETRY.md).

## Run it

From the repository root in PowerShell, using the standard build directory:

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --paper-robust --case testcases/03-high-boundary/case.json --compare-fp64 --output results/paper-robust.csv
```

This command evaluates the saved samples. The previously invalid first query
now gives **`w=1`, matching `w_fp64=1`**. Its patch contains six triangles, and
it uses no whole-mesh fallback. All 240 saved samples pass the raw checks.

For a static slice with a reference panel:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method paper_robust --case testcases/02-edge-vertex/case.json --resolution 64 36 --compare-fp64
```

The primary panel is labelled **ROBUST** and the reference is **FP64**. The
window title identifies the selected method. For the live slider:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method paper_robust --interactive --case testcases/02-edge-vertex/case.json --resolution 64 36
```

Drag the bottom slider, use arrows, or press R/Home to reset. Escape closes.
The acceleration structures, topology, and pipeline persist across updates.
Live calculations still use bounded jobs and cancellation, with the last
completed field visible while the next one runs. Initialization is synchronous.
FP64 comparison remains a separate static/reference operation.

## The correction and its Vulkan mapping

The paper's Section 4 replaces uncertain local ray crossings by evaluating a
small closed auxiliary mesh around those intersections. Section 5 also describes
direct evaluation for queries very close to intersections. See the
[primary paper](https://research-explorer.ista.ac.at/download/22241/22249#page=4).

CPU preprocessing uploads indexed vertex-to-face incidence and signed boundary
edge incidence, preserving vertex IDs, orientation, multiplicity, and duplicate
geometry. No vertex welding or mesh repair takes place. The shader then:

1. Traces all triangle candidates, retaining raw front/back/barycentric counts.
   A near-edge hit selects both edge endpoints' incident faces; a near-vertex
   hit selects that vertex's incident faces. Selected faces are deduplicated.
2. Checks original boundary cones too. A singular closing cone selects the
   incident faces of its edge endpoints. This catches the open/unwelded
   singularity even if its primary ray candidate was omitted.
3. Sorts the selected patch `P` and retraces to count only triangles outside
   it. An interior hit in `P` is also removed from this retained count.
4. Evaluates patch surface angles and the oriented boundary of `P`, cancelling
   internal edges before calculating angles. For a well-defined closed
   auxiliary mesh, its winding must lie within `0.001` of an integer; the
   shader uses that integer in place of the patch's raw ray count.
5. Uses full direct surface summation on the GPU if the ray/patch budget is
   exceeded, the local closure is unresolved, or the proximity guard triggers.
   A non-finite direct result stays invalid; it is not assigned a fabricated
   inside/outside value.

The ordinary auxiliary-mesh identity is:

```text
w_M = retained_crossings + round(w_P + w_cone(P)) - w_cone(M)
```

### Common cone chains must cancel before evaluating singular angles

The original unwelded failure has a valid query inside `M`, but that query lies
on artificial cone edges along the ray. Evaluating the two cone terms separately
would give undefined intermediates. For this case, the same identity is
evaluated through the remaining mesh `R=M-P`:

```text
boundary(R) = boundary(M) - boundary(P)
w_M = retained_crossings - w_cone(R) + w_P
```

The shader subtracts signed incidences of selected faces from each global
boundary edge's coefficient. A zero coefficient is removed **before** evaluating
its angle. New patch-boundary edges that were not original boundary records are
handled with the opposite coefficient. This is algebraic cancellation of common
chains for the selected patch, not treating a singular angle as zero. Every
original boundary record is still visited; the mesh and indexed boundary
workload are unchanged. No integer rounding is applied to this combined
fractional expression.

This chain cancellation, fixed patch budget, and proximity guard are explicit
GPU-port choices. The paper's implementation uses double-precision winding
evaluation and Embree; this port retains FP32 arithmetic and Vulkan ray queries.
It does not claim the reference implementation's general exactness guarantee.

### Proximity and budgets

The default proximity distance is:

```text
32 * FP32_epsilon * max(mesh_bounding_sphere_radius, max_abs_vertex_coordinate)
```

A short segment straddling the query along the same ray axis checks nearby
crossings, since Vulkan may omit an intersection at exactly `t=0`. It only
requests a direct fallback: the primary ray and the winding query still start
at the original effective query. This guard is not a complete point-to-mesh
distance calculation and is not the experiment's surface-exclusion filter.

Defaults are 64 selected triangles per query and 65,536 observed candidates per
traversal. Additional candidates or faces request direct fallback, preserving
correctness rather than using partial counts. `RobustOptions` exposes budgets,
epsilon, proximity, batch sizes, and cancellation for tests/future experiments;
these are not all CLI options yet. The auxiliary closure tolerance is `0.001`.

## CSV diagnostics

The CSV keeps `x,y,z,w`, optional `w_fp64`, and raw warning counts. It adds:

```text
paper_flags,back_hits,front_hits,near_edge_hits,
patch_faces,retained_back_hits,retained_front_hits,fallback_faces,auxiliary_winding
```

Flags combine as bits:

| Value | Meaning |
| --- | --- |
| 1 | Primary/recount traversal exceeded its candidate cap |
| 2 | Unexpected candidate type |
| 4 | An original boundary cone was singular |
| 8 | An observed primary hit was near an edge/vertex |
| 16 | A nearby crossing/proximity or `t=0` warning |
| 32 | A local patch was evaluated |
| 64 | Direct GPU fallback was used |
| 128 | Patch capacity was exceeded |
| 256 | Final winding value is invalid/non-finite |
| 512 | Recount/auxiliary closure could not be certified locally |
| 1024 | Common cone chains were cancelled to evaluate a singular intermediate |

Raw warning bits remain set after successful correction. A patch can also lead
to fallback, so patch/fallback counts can overlap. **A nonzero flag does not
automatically mean the final winding is invalid**; bit 256 indicates a final
invalid result. `auxiliary_winding` is NaN when unused or when the common-chain
expression was required. Check `w` for the actual winding result.

For the original first query, the CSV now contains approximately:

```text
x=4.8000001907348633, y=0, z=0
w=1, w_fp64=1, paper_flags=1068
patch_faces=6, fallback_faces=0, auxiliary_winding=nan
```

Here `1068=4+8+32+1024`: the singularity was detected and resolved locally.
Saved-sample validation checks every returned value and counts non-finite values
as failures. Raw slice comparisons remain diagnostic. Neither mode yet applies
the predefined distance-based exclusion required for final experiment metrics.

## Timing, memory, and verification limits

CPU topology preparation, geometry/metadata upload, and BLAS/TLAS builds are
setup costs. Every winding value, patch correction, and direct fallback is
calculated on Vulkan. Test-only CPU double surface-angle oracles are independent
of the patch identity and are never a timed production method.

Evaluation reports GPU timestamps grouped into initial rays/proximity checks,
boundary discovery/reconstruction, local correction/recount/finalization, and
direct fallback passes. Empty conditional passes still have measured dispatch
overhead. Query upload/initialization and download are separate. Wall time
includes per-job resources, packing, submissions, waits, and readback, and
excludes the separately reported cached setup.

Result and patch scratch buffers are bounded by the active query batch and
reused. Result/scratch guards are verified after each batch, including partial
batches. Input queries are uploaded once per job. The CPU retains the complete
returned diagnostic vectors. Checkpoint 15 additionally caches these buffers
across jobs, groups submissions, skips absent fallback work and tracks owned
Vulkan allocation peaks. See [performance](PERFORMANCE.md) for current measurements,
memory-accounting scope and target limitations.

Completely omitted closed-mesh intersections can still provide no warning to
this Vulkan port. Boundary discovery helps open singularities but does not
certify all missed hits. Truly on-surface queries have no unique off-surface
winding value; an undetected surface configuration can still return a finite
value. Independent references, the later distance filter, broader cases, and
the final metrics remain necessary.

## Verification results

Verified on 2026-12-07 on the RTX 3050 Ti Laptop GPU, MSVC 19.42 and Vulkan SDK
1.4.357: standard Debug and Release builds and all 30 enabled tests passed with
zero Vulkan validation errors/warnings. Robust and heatmap SPIR-V validated for
Vulkan 1.3. Six invalid CLI combinations were rejected. Captures were inspected,
and Debug/Release paired CSVs and final slider planes were checked numerically.

Raw comparisons with Vulkan FP64 on the same effective inputs:

| Input | Queries | Finite pairs | MAE | Max error | Classification |
| --- | ---: | ---: | ---: | ---: | ---: |
| Typical saved samples | 240 | 240 | `3.812e-17` | `2.220e-16` | 100% |
| Octahedron saved samples | 1,000 | 1,000 | `2.392e-17` | `2.220e-16` | 100% |
| Unwelded saved samples | 240 | 240 | `2.158e-8` | `1.788e-7` | 100% |
| Aligned octahedron, 32 x 18 | 576 | 576 | `2.417e-17` | `2.220e-16` | 100% |
| Shrunken soup 0.7, 32 x 18 | 576 | 576 | `7.144e-8` | `5.030e-7` | 100% |
| Small hole, 32 x 18 | 576 | 576 | `8.022e-9` | `9.973e-8` | 100% |

The unwelded set used two local patches, the aligned octahedron slice used 148,
and none of these six runs needed a whole-mesh fallback. Forced fallback,
overflow, invalid detected surface, non-manifold and repeated sheets are covered
by separate GPU fixtures. These raw checks do not certify the final accuracy
target or every possible mesh/query configuration.

## Source map

| File | Responsibility |
| --- | --- |
| `src/mesh/robust_topology.hpp` / `.cpp` | Indexed incidence CSR and signed edge metadata |
| `src/algorithms/paper_robust/paper_robust.hpp` / `.cpp` | Cached GPU resources, bounded multi-pass jobs, timings, readback and guards |
| `shaders/paper_robust/winding.comp` | Local selection, auxiliary/combined-chain correction, and direct fallback |
| `shaders/common/solid_angle_fp32.glsl` | Shared stable cone and surface-angle arithmetic |
| `src/app/brute_force_run.cpp` | Method execution, reference comparison, counters and CSV |
| `src/app/heatmap_run.cpp` | Persistent viewer evaluator with context-safe lifetime |
| `tests/robust_topology_tests.cpp` | Independent checks of metadata incidence/orientation |
| `tests/paper_robust_gpu_tests.cpp` | Analytic, non-manifold, singular, overflow, fallback, cancellation, and real-case checks |

Verification results are recorded in [PROGRESS.md](PROGRESS.md). Checkpoint 12
reuses the same numerical foundation for bounded retries. Checkpoint 13 adds
[shared distance exclusion and numerical evaluation](EVALUATION.md) for method
pairs. Fair warm timing and memory measurements remain checkpoint 15.
