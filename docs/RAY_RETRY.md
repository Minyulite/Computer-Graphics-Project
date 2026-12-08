# Checkpoint 12: bounded ray retries

`ray_retry` is the experimental extension: change the ray direction when a
detected edge/vertex or cone problem makes an attempt suspicious. Every accepted
attempt uses its own crossing count and a freshly evaluated cone. Unresolved
queries use direct surface summation on Vulkan. This mode builds no local
auxiliary patches or face-incidence table.

`paper_robust` remains the local-correction baseline. Both use the same stable
FP32 angle kernel, effective FP32 mesh/query inputs, proximity guard, and direct
surface-angle fallback. The experiment will measure whether extra rays reduce
correction cost while retaining accuracy. This checkpoint establishes the
implementation and diagnostics; it does not establish a speedup.

## Run it

From the repository root in PowerShell, using the usual paths:

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --ray-retry --case testcases/03-high-boundary/case.json --compare-fp64 --output results/ray-retry.csv
```

This uses the saved expected samples. The original unwelded singular query
returns 1 after one retry, without a whole-mesh fallback. The optional reference
is the existing Vulkan FP64 brute force on the same promoted effective inputs.

For slice pixels, add `--slice --resolution 64 36`. To display paired fields:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method ray_retry --case testcases/02-edge-vertex/case.json --resolution 64 36 --compare-fp64
```

The left field is labelled **RETRY** and the right is **FP64**. For the live
slider, run:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method ray_retry --interactive --case testcases/02-edge-vertex/case.json --resolution 64 36
```

Mouse dragging and arrow keys move the plane, R/Home resets it, and Escape
closes. Geometry, boundary, acceleration structures and pipeline persist across
accepted updates. Superseded calculations are cancelled between completed GPU
submissions. The last complete field stays visible during the next calculation.
Initialization itself is synchronous. FP64 comparison remains a separate static
operation. The default heatmap method is still brute force.

## Schedule and policy

Manifest `retry` settings supply `barycentric_epsilon`, `max_retries`, the ordered
retry `directions`, and the required `brute_force` fallback. The primary direction
is still `ray_direction`. `max_retries` counts additional main rays: two retries
permit at most three attempts per query. Only the specified prefix of the
direction list is used, without cycling or generating random directions.

When the manifest has `retry: null`, this mode explicitly uses the default
epsilon `1e-5`, two retries, and these two directions:

```text
(.40824829, .577350269, .707106781)
(.620173673, .277350098, .733799386)
```

The CLI prints whether the schedule came from the manifest or defaults, and
prints the effective FP32 vectors. Directions are not normalized implicitly;
each gets its own conservative ray endpoint. The API supports zero through eight
retries and requires enough valid vectors for the selected prefix. Execution
uses epsilon in `[0,1/3]`, matching the local-correction baseline. The original
query position is never displaced and no input vertices are welded or repaired.

For each query:

1. Trace all primary triangle candidates and run the same short proximity guard
   used by `paper_robust`.
2. A truncated traversal, unexpected candidate, or detected nearby crossing
   requests immediate direct GPU fallback. Changing direction is not used to
   bypass an incomplete result or a detected surface-proximity problem.
3. A near-edge/vertex hit (`min(u,v,1-u-v) <= epsilon`) rejects that attempt.
   Its unused cone need not be evaluated. Otherwise accumulate the cone with
   the apex directly behind the **current** ray. A singular/non-finite cone
   rejects the attempt; partial sums are discarded.
4. Accept only an attempt with no current warning bits, using:

   ```text
   w(q) = back_hits - front_hits - cone_sum(current_direction)/(4*pi)
   ```

5. For a detected barycentric/cone problem, try the next configured vector while
   budget remains. Reset all per-attempt counts and cone sums. Earlier warnings
   remain diagnostic history and do not automatically reject a later clean ray.
6. If the numerical retry budget is exhausted, sum every input triangle's solid
   angle directly on Vulkan. Non-finite direct results remain invalid.

The cone must change with the ray. A regression uses an open square where the
primary ray hits an internal edge and the retry ray misses the square. The
accepted cone winding is `-1/6`, giving the correct field `1/6` with zero retry
crossings. Reusing the old cone would produce a different answer.

## CSV and counters

The existing `x,y,z,w` and optional `w_fp64` columns are followed by:

```text
retry_flags,primary_flags,last_flags,attempts,retries,direction_index,
total_candidates,fallback_faces,last_back_hits,last_front_hits,last_near_edge_hits
```

`attempts` counts main rays actually traced on the GPU; `retries=attempts-1`.
Completed queries skip subsequent scheduled attempts. `direction_index=0`
means the primary direction; positive values select the corresponding retry.
`-1` means the final value came from direct fallback. Hit counts and `last_flags`
describe the **last attempt**, while `primary_flags` describes the first.
`total_candidates` sums counted triangle hits across main attempts, excluding
guard-segment hits, internal BVH work and an extra candidate that triggered the
cap. `fallback_faces` is zero or the full mesh triangle count.

`retry_flags` combines warning history and final path/status bits:

| Value | Meaning |
| --- | --- |
| 1 | A traversal exceeded its candidate cap |
| 2 | Unexpected candidate type |
| 4 | A cone/final ray-formula calculation was singular or non-finite |
| 8 | Observed near-edge/vertex candidate |
| 16 | Proximity/near-origin crossing warning |
| 32 | Final result accepted after at least one retry |
| 64 | Direct GPU fallback used |
| 128 | Numerical retry budget exhausted |
| 256 | Final winding value is invalid/non-finite |
| 1024 | At least one additional main ray was actually traced |

A successful retry retains its earlier warning bits. Thus flags such as 1064
(`8+32+1024`) indicate an accepted retry, not a final failure. Check bit 256 and
`w` for invalid final output. Retry-specific flags differ from the local-patch
status bits of `paper_robust`, which retain their existing `paper_flags` CSV.
Existing brute-force/base/robust CSV schemas are unchanged.

Terminal counters report queries retried, successful retry queries, exhausted
budgets, direct fallbacks, invalid results, total main rays, extra retry rays,
maximum attempts and counted candidates. They are decoded from GPU diagnostics.

## Verification and limits

The independent GPU regression covers the changed-cone square, open and closed
vertex hits, signed non-manifold triangles, clean primary acceptance, zero and
maximum budgets, repeated bad directions, an unused schedule suffix, candidate
overflow, finite proximity fallback, detected surface invalidity, partial batches,
guards, cancellation/reuse, and actual testcase points. Its CPU double surface
`atan2` oracle uses no ray/cone identity. The aligned 32 x 18 octahedron slice
has 148 retried queries; all 576 analytic samples pass without fallback. All
240 unwelded saved samples pass, with two queries accepted after one retry and
no direct fallback. The first previously invalid sample now returns 1.

The current Vulkan specification describes expected watertightness using
"should" language rather than a universal mandatory guarantee; see
[ray traversal and watertightness](https://docs.vulkan.org/spec/latest/chapters/raytraversal.html).
An entirely omitted closed-mesh hit can emit no barycentric warning. A finite
but inaccurate cone can also evade these diagnostics. A clean attempt therefore
does not certify correctness for every mesh/query. Retries have no unconditional
accuracy guarantee.

The shared proximity segment is not a complete distance-to-mesh calculation.
On-surface winding has no unique off-surface value, and an undetected surface
configuration can return a finite result. Checkpoint 13 supplies the predefined
distance exclusion and shared accuracy gates in the separate
[`--evaluate` command](EVALUATION.md). Paired research-method/error displays,
memory accounting and warm full-workload benchmarking remain later checkpoints. Raw numerical
comparison includes every query; non-finite values count as failed classifications.

Setup reports CPU boundary extraction, geometry/edge uploads, BLAS/TLAS builds
and pipeline creation separately. Every production winding/retry/fallback value
runs on Vulkan. Per-job uploads include effective queries and the short direction
schedule. GPU result/readback buffers are bounded by the active batch and reused;
the CPU keeps the complete returned diagnostics. No face-incidence/patch scratch
is allocated for this variant.

GPU phase timestamps include traces/guards, cone work, decisions and conditional
direct fallback passes. Checkpoint 15 stops scheduling subsequent attempts when
GPU flags show the entire active batch is resolved, and skips absent fallback
work. Individual accepted lanes still share dispatch overhead with unresolved
lanes. Counters only count rays actually executed. Job wall time includes CPU
packing, submissions, fence waits and readback; workspaces persist across calls
of matching sizes. Cached setup is separate. See [performance](PERFORMANCE.md)
for warm timing, allocation scope and the full-resolution assessment.

Verified on 2026-12-07 on the RTX 3050 Ti Laptop GPU, MSVC 19.42 and Vulkan SDK
1.4.357: standard Debug and Release builds and all 35 enabled CTests passed with
zero validation errors/warnings. Retry, robust and heatmap SPIR-V validated for
Vulkan 1.3. The retry shader uses Shader/RayQueryKHR capabilities only, with no
Float64 requirement. Six invalid CLI combinations were rejected; paired and
final-slider CSVs were independently checked in both configurations.

Raw comparisons with Vulkan FP64 on identical effective inputs:

| Input | Queries | Queries retried | Mean absolute error | Max error | Direct fallbacks |
| --- | ---: | ---: | ---: | ---: | ---: |
| Typical saved samples | 240 | 2 | `3.812e-17` | `2.220e-16` | 0 |
| Octahedron saved samples | 1,000 | 0 | `2.392e-17` | `2.220e-16` | 0 |
| Unwelded saved samples | 240 | 2 | `2.158e-8` | `1.788e-7` | 0 |
| Aligned octahedron, 32 x 18 | 576 | 148 | `2.417e-17` | `2.220e-16` | 0 |
| Small hole, 32 x 18 | 576 | 0 | `8.022e-9` | `9.973e-8` | 0 |
| Shrunken soup 0.7, 32 x 18 | 576 | 0 | `7.144e-8` | `5.030e-7` | 0 |

Every listed pair was finite with 100% raw classification agreement. Retried
queries in these runs each needed one additional ray. Forced fallback and
exhaustion are covered separately by the GPU fixtures. These runs are correctness
checks, not a final experiment or a universal accuracy guarantee. See
[PROGRESS.md](PROGRESS.md) for handoff state and remaining work.

## Source map

| File | Responsibility |
| --- | --- |
| `src/algorithms/ray_retry/ray_retry.hpp` / `.cpp` | Cached scene/boundary/pipeline, schedule validation, bounded jobs, timings and readback |
| `shaders/ray_retry/winding.comp` | Per-query attempt state, fresh cone evaluation, decisions, fallback and counters |
| `shaders/common/solid_angle_fp32.glsl` | Shared stable cone and direct surface-angle arithmetic |
| `shaders/common/ray_proximity.glsl` | Shared near-origin guard for both compared methods |
| `src/app/brute_force_run.cpp` | Method selection, settings, counters, comparison and retry CSV |
| `src/app/heatmap_run.cpp` | Persistent retry evaluator with context-safe lifetime |
| `tests/ray_retry_gpu_tests.cpp` | Analytic/independent retry, fallback, boundedness, guards and real-case regressions |
