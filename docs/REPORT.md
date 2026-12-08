# Final report: GPU generalized winding numbers on Vulkan

Checkpoint 16 draft, 2026-12-08. The structure, testcase assessment and
reproducible commands are final. Numerical results come from one run of
`tools/checkpoint16/run_experiments.ps1` on a ray-query GPU and are filled in
from its `results.md` (section 6). Until then, no accuracy, speed or memory
claim in this report is a measured final result.

## 1. Goal

Evaluate the generalized winding number on 2D slices through static triangle
meshes on the GPU, and compare the paper's ray-crossing formulation (crossings
minus boundary cones, with its local robustness correction) against brute-force
solid-angle summation and a proposed bounded ray-retry variant. The proposal's
targets are 1920 x 1080 queries in at most 16.6 ms of GPU time, mean absolute
error <= 1e-4 and inside/outside agreement >= 99.99% away from the surface, and
at most 256 MB of GPU memory overhead excluding the input mesh
([project scope](PROJECT.md)).

## 2. Methods and implementation

All methods run as Vulkan compute shaders on the same FP32-effective inputs
(vertices and query points rounded to float32 once, on the host).

| Method | Formulation | Implementation notes |
| --- | --- | --- |
| `brute_force` | Sum of signed triangle solid angles (Van Oosterom-Strackee) | Query x face tiles with compensated (Kahan) FP32 sums carried across tiles; an FP64 variant is the reference. [BRUTE_FORCE.md](BRUTE_FORCE.md) |
| `paper_base` | Signed +x ray crossings minus oriented boundary-edge cones | BLAS/TLAS + `VK_KHR_ray_query` all-hit traversal; no robustness, used as the uncorrected baseline. [PAPER_BASE.md](PAPER_BASE.md), [NUMERICAL_STABILITY.md](NUMERICAL_STABILITY.md) |
| `paper_robust` | `paper_base` plus the paper's local patch correction | Near-edge/vertex hits select a local auxiliary patch whose cones replace the ambiguous crossing; bounded GPU direct fallback. [PAPER_ROBUST.md](PAPER_ROBUST.md) |
| `ray_retry` | Same formulation, proposed robustness | Barycentric warning check, up to `max_retries` fixed alternative directions with recomputed cones, then GPU brute-force fallback. [RAY_RETRY.md](RAY_RETRY.md) |

Shared infrastructure: capability-based device selection with validation
([SETUP.md](SETUP.md)), cached per-query workspaces, submission batching and
timestamp phases ([PERFORMANCE.md](PERFORMANCE.md)), FP64 point-to-triangle
distance and reference evaluation ([EVALUATION.md](EVALUATION.md)), and the
linked 3D/heatmap comparison viewer ([COMPARISON_VIEWER.md](COMPARISON_VIEWER.md)).
The corrected methods and `paper_base` use the same adaptive tiling: the query
batch stays large and the boundary-edge tile shrinks to bound cone work at
262,144 query/edge pairs per dispatch.

## 3. Testcases and suitability assessment

Inputs follow the OBJ + JSON contract in [testcases/README.md](../testcases/README.md)
and are generated deterministically by `tools/generate_testcases/`. The review
in [REVIEW_NOTES.md](../testcases/REVIEW_NOTES.md) raised three concerns before
the final evaluation; checkpoint 16 addresses each of them without changing any
mesh.

| Family | Question | Intended condition | Assessment |
| --- | --- | --- | --- |
| `01-typical` (closed trefoil tube, 19,200 faces) | Does `paper_robust` match brute force on an ordinary mesh, and how much faster is it? | Few boundary edges, ordinary rays | Suitable. Closed mesh, so cone cost is zero and the comparison isolates ray traversal vs O(Q x F) summation. `small-hole` (\|B\|/\|F\| ~ 0.001) adds a real opening; it now has 2,263 fractional FP64 references (539 values away from 0 and 1). |
| `02-edge-vertex` (octahedron on a 1/16 lattice, 8,192 faces) | Does `ray_retry` reach the paper's accuracy on degenerate rays, and at what retry/fallback cost? | +x rays through shared edges and vertices | Suitable after a fix. The saved random samples never met the near-edge condition (review item 1), so they could not test robustness. The new `variants/aligned-slice-64x36` saves all 2,304 pixel centres of the evaluation slice. Its plane z = 1 is a lattice plane, so every ray crosses the surface on a mesh edge. Expected values are analytic (\|x\|+\|y\|+\|z\| < 2) and agree with FP64 brute force to 2.2e-16. `offset-1e-03..1e-06` move the slice off the lattice. |
| `03-high-boundary` (01 knot as a triangle soup, \|B\|/\|F\| = 3) | Where does the boundary-cone term stop paying off against brute force? | Many boundary edges | Suitable as a limitation study. Zero-gap `unweld-r*` variants vary \|B\| with an unchanged field (the closed-knot field), isolating cone cost. `soup-shrink-0.7/0.9` open real gaps and now have 2,277/2,263 fractional references (review item 2). |

Resolution ablation (review item 3): the `res-*` variants change the slice
extent along with the pixel count, so their timings mix query count with the
fraction of rays that cross the mesh. The ablation therefore uses each base
manifest with `--resolution W H`, which keeps the physical extent and changes
only the sampling density. `res-*` remain available for the exact-lattice
robustness question but are not used for scaling.

Remaining testcase limits:

- At 1920 x 1080, case 02's pixel centres are exactly on the lattice for only
  about half the rows/columns (division by non-powers of two); the rest are
  within one FP32 ulp. The aligned-slice variant fixes z = 1 exactly, so its
  rays hit edges regardless of x and y.
- Zero-gap unwelding changes topology but not geometry. It measures cost, not
  a different field.
- Scaling meshes (`scale-*`) are git-ignored and must be generated before the
  run (`python tools/generate_testcases/generate.py --parts scaling`); the
  runner records any missing mesh as not run.
- Saved references stop at a 64 x 36 grid. Larger slices are checked against the
  FP64 Vulkan reference computed during `--evaluate`.

## 4. Experimental setup

- Build: Release (`cmake --build --preset release`), `--no-validation` for all
  measurements. Correctness tests run separately with validation (CTest).
- Inputs: FP32-effective vertices and queries; FP64 Vulkan brute force on the
  same rounded inputs is the reference.
- Accuracy (`--evaluate`): queries within the manifest's surface-exclusion
  distance (FP64 exhaustive point-to-triangle distance, `distance <= d`) are
  excluded before any winding evaluation. d = 0.01 for cases 01 and 03,
  0.002 for case 02. Classification is `w > 0.5`. Pass = MAE <= 1e-4 and
  agreement >= 99.99% over eligible finite pairs. Saved-sample runs also check
  the FP64 reference against the saved expected values.
- Method pairs: each query set runs the manifest pair and a second pair
  (`--methods`), so `brute_force`, `paper_robust` and `ray_retry` are all
  measured against the reference. `paper_base` is benchmarked but has no
  accuracy target, since it has no robustness.
- Performance (`--benchmark`): one warmup and five measured runs per method,
  order alternated AB/BA, GPU timestamp compute time, setup and wall time,
  isolated application-owned memory peaks and repeat-value fingerprints. The
  1920 x 1080 step uses fewer runs if its estimate exceeds the 30-minute budget.
- Retry parameters: the manifest's `retry` block (case 02/03: barycentric
  epsilon 1e-5, two alternative directions, brute-force fallback); case 01 uses
  the defaults.
- The viewer is not a timing tool: it computes `methods[0]` first, so its
  displayed millisecond values carry an order bias. Use `--benchmark`.

## 5. Reproducible commands

From the repository root on a GPU with `VK_KHR_ray_query` and FP64 shaders:

```powershell
python tools/generate_testcases/generate.py --parts scaling
```

```powershell
powershell -ExecutionPolicy Bypass -File tools\checkpoint16\run_experiments.ps1
```

The runner builds Release, then writes accuracy, ablation and benchmark outputs
and `results.md` with figures under ignored `results\checkpoint16\<timestamp>\`,
and zips the folder. `-Quick` runs only the base cases at 64 x 36. `-SkipScale`
leaves out the large meshes. `-SkipAccuracy`, `-SkipAblation` and `-SkipSweeps`
repeat parts. The report can be rebuilt from a results folder:

```powershell
python tools/checkpoint16/make_report.py results/checkpoint16/<timestamp>
```

The committed checkpoint 16 reference samples are regenerated (about two
minutes, only needed after a mesh or slice change) with:

```powershell
python tools/generate_testcases/references.py
```

Single runs, for checking one number:

```powershell
.\build\msvc\bin\Release\winding_lab.exe --evaluate --case testcases/02-edge-vertex/variants/aligned-slice-64x36/case.json --no-validation --output results/manual/aligned.csv
```

```powershell
.\build\msvc\bin\Release\winding_lab.exe --evaluate --case testcases/03-high-boundary/case.json --slice --resolution 64 36 --methods paper_robust ray_retry --no-validation --output results/manual/03-slice.csv
```

```powershell
.\build\msvc\bin\Release\winding_lab.exe --benchmark --case testcases/03-high-boundary/case.json --resolution 64 36 --methods paper_robust ray_retry --warmup 1 --iterations 5 --no-validation --output results/manual/03-bench.json
```

## 6. Results

**Pending the RTX run.** Copy the tables and figures from the run's `results.md`
here, with the GPU, driver and commit it records:

- 6.1 Accuracy per case and variant (MAE, max error, agreement, patch/retry/fallback fractions).
- 6.2 Resolution ablation at a fixed extent (accuracy and the GPU-time ladder).
- 6.3 Scaling with triangle count (cases 01, 02) and with boundary edges (case 03).
- 6.4 Heatmaps: reference, both methods and log absolute error per slice.

Preliminary measurement (user-run after the `paper_base` tiling fix, RTX 3050 Ti
Laptop GPU, Release, 64 x 36, warm, GPU compute ms):

| Case | `paper_base` | `paper_robust` | Note |
| --- | --- | --- | --- |
| 01-typical | 0.03 | 0.05 | closed mesh, no cone work |
| 02-edge-vertex | 0.02 | 0.97 | robust correction active on aligned rays |
| 03-high-boundary | 89.91 (576 dispatches) | 122.65 (1,161 dispatches) | 57,600 boundary edges |

Value fingerprints matched across repeated runs. These numbers come from a
checkpoint 15 benchmark, not the checkpoint 16 runner. They show the order of
magnitude only.

## 7. Discussion and limitations

- **Boundary cost.** Cone work is O(Q x \|B\|). Scaling case 03's 64 x 36 time
  linearly by query count (x900) gives about 81 s for `paper_base` and 110 s for
  `paper_robust` at 1920 x 1080, about 5,000 times the 16.6 ms target. For
  triangle soup the ray formulation is not the right tool, and brute force (O(Q
  x F) with no cone term) is the reference point. The 1080p target is only
  plausible for closed or nearly closed meshes; the ladder results decide it.
- **Missed intersections.** Neither robustness strategy can detect a crossing
  that traversal never reports. Retries change direction only after a detected
  warning.
- **On-surface queries.** The winding number is undefined on the surface.
  Queries within the exclusion distance are excluded from every metric, and
  their share is reported.
- **Precision.** All timed methods are FP32 with compensated sums. FP64 is used
  only for the reference and the distance mask.
- **Measurement scope.** Times include instrumentation and synchronization.
  Laptop clocks and temperature vary between runs, and the order alternation
  reduces but does not remove the bias.

## 8. AI use

Implementation and documentation were assisted by Codex (checkpoints 1-15) and
Claude Code (checkpoint 15 continuation and checkpoint 16). Corrections and
verification are recorded in [AI_USE.md](AI_USE.md).
