# Checkpoint 13: shared surface exclusion and accuracy evaluation

`--evaluate` runs the two research methods in the manifest's `comparison` array
against a Vulkan FP64 brute-force numerical reference. Both methods use the same
effective FP32 mesh and query coordinates, the same query order, and one shared
distance mask. All winding, reference and distance calculations run on Vulkan.
The CPU aggregates the returned values and writes reports.

This is a headless correctness run. The existing heatmap and slider commands
remain available; checkpoint 14's [paired-method/3D viewer](COMPARISON_VIEWER.md)
displays raw method differences. Submission
and slider speed optimization remains checkpoint 15.

## Run it

From the repository root in PowerShell, using the existing build directory:

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --evaluate --case testcases/02-edge-vertex/case.json --slice --resolution 32 18 --output results/evaluation-aligned.csv
```

The output files are `results/evaluation-aligned.csv` and
`results/evaluation-aligned.csv.summary.json`. Parent output directories are
created when needed. Without `--output`, the terminal still reports results.
Release uses the corresponding `build/msvc/bin/Release/winding_lab.exe` path.

For the other two method pairs on their saved sample sets:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --evaluate --case testcases/01-typical/case.json --output results/evaluation-typical.csv
.\build\msvc\bin\Debug\winding_lab.exe --evaluate --case testcases/03-high-boundary/case.json --output results/evaluation-unwelded.csv
```

Without `--slice`, expected-sample positions are used, and the reference is also
checked against their saved values. With `--slice`, queries are pixel centers;
`--resolution W H` preserves the manifest's physical extent. The aligned 32 x 18
octahedron slice exercises edge hits that its saved sample set mostly avoids.
Start with small offline grids: distance and reference evaluation both visit
every triangle for every query.

`--methods A B` (checkpoint 16) replaces the manifest's pair for one run, so
every accuracy method can be measured on every case. It accepts `brute_force`,
`paper_robust` and `ray_retry`; `paper_base` is rejected before Vulkan starts
because it has no robustness and no accuracy target.

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --evaluate --case testcases/03-high-boundary/case.json --slice --resolution 32 18 --methods paper_robust ray_retry
```

Evaluation otherwise selects the manifest's pair and FP32/FP64 precision policy. Do not
combine it with `--method`, another execution mode, `--precision`,
`--compare-fp64`, or window options. FP64 device support is required. Ordinary
`--compare-fp64` commands retain their earlier raw diagnostic behavior.

## Distance policy

1. Read `evaluation.surface_exclusion_distance` from the manifest, in absolute
   mesh/world units. There is no evaluation-time threshold override.
2. Round mesh vertices and queries to FP32, as for the compared winding methods.
3. Before calculating winding, compute the unsigned minimum point-to-triangle
   distance over every input face using Vulkan FP64. The shader considers the
   triangle interior and all three segments. Collinear/repeated-index faces
   still contribute their segments or points. No welding or repair occurs.
4. Exclude a query exactly when its computed distance is **less than or equal
   to** the prescribed distance. An epsilon of zero excludes computed on-surface
   points. An invalid distance aborts evaluation rather than creating a mask.
5. Reuse that mask for both methods and every filtered metric. Winding values,
   barycentric warnings, retry success and reference validity cannot change it.

The FP64 distance calculation is a numerical geometric calculation, rather than
an exact-arithmetic predicate. Queries extremely close to the cutoff can be
sensitive to rounding. Analytic tests exercise an exactly representable cutoff
and the neighboring FP32 values on each side.

Excluded rows and their winding values remain in the CSV. Both methods and the
reference still evaluate **all** queries: exclusion controls accuracy metrics,
not which work is timed. The short proximity guard in the ray methods remains
separate from this exhaustive distance calculation.

## Accuracy rules

Every method reports both raw and distance-filtered statistics:

- Counts of total, selected, excluded and finite pairs, including separate
  non-finite method/reference counts and non-finite absolute errors.
- Mean and maximum absolute error over finite pairs. Their denominator is
  reported explicitly. A finite-only mean cannot conceal an invalid selected
  value, because passing additionally requires every selected pair to be finite.
- Classification agreement, using **`w > classification_threshold`** for both
  values. Its denominator includes every selected query. A non-finite value on
  either side counts as a failed classification.

Passing requires a nonempty eligible set, all eligible pairs finite, mean
absolute error <= `1e-4`, and classification agreement >= `0.9999` (99.99%).
Maximum error is diagnostic. An empty set fails and exports undefined error/
agreement metrics as JSON `null`. In saved-sample mode, the filtered Vulkan
reference versus saved expected values must pass these same checks too.

The final exit code is 0 only if both filtered method checks, the optional saved
reference check, and Vulkan error checks pass. A numerical failure still exports
the CSV and summary and returns exit code 1. Input, device or I/O errors also
return 1 with an explanatory error. The summary's `passed` concerns numerical
evaluation; the final terminal shutdown report also records validation messages.

The FP64 reference is supported by the existing independent CPU/analytic test
fixtures. Agreement with it does not establish exactness for every possible
mesh or query. These checks certify only the recorded input/query set.

## Files and counters

CSV starts with:

```text
query_index,x,y,z,distance,excluded,w_reference_fp64[,w_expected]
```

Each compared method then has its own prefixed columns:

```text
METHOD_w,METHOD_abs_error,METHOD_classification_agrees,METHOD_flags,
METHOD_patch_faces,METHOD_attempts,METHOD_extra_rays,METHOD_direction_index,
METHOD_fallback_faces
```

Non-finite winding/errors remain numeric `nan`/`inf` text. Agreement is 0 for
invalid pairs, including excluded rows. Existing robust/retry flag definitions
apply in their respective method columns. `attempts` and `extra_rays` count
actual retry-method main rays; they are zero for other methods, not estimates
of the paper method's internal ray count. Direction index is blank for those
other methods; for retries it is 0 for primary, positive for a scheduled retry,
and -1 for direct fallback.

The JSON includes effective-input/precision policy, geometry and query counts,
manifest paths, exclusion and classification thresholds, method order, GPU and
driver, build configuration, retry schedule/epsilon, batch limits, timings,
metrics, and work counters. Counters are reported for all queries and again for
eligible queries, including warning/invalid counts, local patches and faces,
retry queries/rays/exhaustion, and direct fallbacks/faces. Fractions use the
corresponding query count and are `null` for an empty set. Total main-ray and
candidate counts are available for retries; they are JSON `null` for methods
whose diagnostics do not supply those totals.

All-query timings include work on excluded queries. Eligible-work counts are a
subset of that work, not a separately timed run. Geometry/pipeline setup, FP64
reference and distance timings are recorded separately where available; brute
force includes its own setup in job wall time. These single runs do not provide
fair warm speedup, final memory overhead, or 1080p frame-time measurements.

## Verification

Verified on 2026-12-08 with the RTX 3050 Ti Laptop GPU, MSVC 19.42 and Vulkan SDK
1.4.357: standard Debug and Release builds and all 41 enabled CTests passed with
zero validation errors/warnings. The distance shader validates for Vulkan 1.3
and has Shader/Float64 capabilities. Analytic tests cover face/edge/vertex and
oblique distances, degenerates, scales, exact cutoff neighbors, tiling, guards
and cancellation. Failure fixtures check invalid eligible values, empty sets,
bad saved references, retained raw NaNs, JSON nulls and CLI exit codes.

The following recorded comparisons pass both filtered checks, with 100%
classification agreement. Values in the last column follow the listed method
order; the reference uses the same effective inputs.

| Input | Method pair | Queries | Excluded | Filtered MAE, respectively |
| --- | --- | ---: | ---: | --- |
| Typical saved samples | brute_force / paper_robust | 240 | 0 | `2.654e-8` / `3.812e-17` |
| Octahedron saved samples | paper_robust / ray_retry | 1,000 | 0 | `2.392e-17` / `2.392e-17` |
| Aligned octahedron, 32 x 18 | paper_robust / ray_retry | 576 | 0 | `2.417e-17` / `2.417e-17` |
| Unwelded saved samples | brute_force / ray_retry | 240 | 0 | `2.654e-8` / `2.158e-8` |
| Small hole, 32 x 18 | brute_force / paper_robust | 576 | 5 | `2.705e-8` / `7.915e-9` |
| Shrunken soup 0.7, 32 x 18 | brute_force / ray_retry | 576 | 2 | `2.030e-8` / `7.157e-8` |

The aligned slice uses 148 local patches or 148 one-ray retries, respectively,
without direct fallback. Its distances also match an independent analytic
octahedron calculation. Twenty-two CSV/JSON report pairs were independently
recomputed, including failure cases and work counts. Debug/Release aligned and
unwelded numerical CSVs are byte-identical. These checks do not establish an
accuracy advantage or speedup for either corrected method. Raw artifacts are
under ignored `results/checkpoint13/` and `build/msvc/tests/evaluation*/`.

## Source map

| File | Responsibility |
| --- | --- |
| `shaders/evaluation/surface_distance.comp` | Tiled FP64 unsigned distance and inclusive mask |
| `src/algorithms/surface_distance/` | Validated inputs, Vulkan resources/submissions, cancellation and guarded readback |
| `src/evaluation/metrics.*` | Shared metric denominators, pass criteria and work aggregation |
| `src/evaluation/evaluate.*` | One query set/mask, method pair/reference execution, CSV/JSON and reporting |
| `tests/surface_distance_gpu_tests.cpp` | Analytic distances, boundaries, degenerate/scaled geometry, tiling and guards |
| `tests/evaluation_metrics_tests.cpp` | Invalid/empty failures, target/threshold boundaries and counters |
| `tests/evaluation_gpu_tests.cpp` / `evaluation_cli.cmake` | Actual method masks, exports, failure exit codes and CLI validation |

The current validation results and remaining work are recorded in
[PROGRESS.md](PROGRESS.md). Testcase inputs have not been changed.
