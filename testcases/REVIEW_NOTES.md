# Testcase review notes

Reviewed on 2026-12-07 against `main`, with
`testcases/procedural-meshes` at commit `386c824`.

## Decision: proceed with implementation, revisit the data later

The current cases are useful development inputs. The concerns below do not
block starting the Vulkan implementation. They affect the strength of numerical
validation and the interpretation of benchmark results, and should be addressed
before the final evaluation.

Meshes, sample sets, and experiment parameters can be revised later while
keeping the OBJ + JSON contract stable. Load paths, slice parameters, comparison
methods, and retry settings from the manifest rather than hardcoding a specific
mesh, resolution, or testcase ID. Changes to the input contract itself would
need corresponding loader changes.

No algorithm code, generators, meshes, or manifests were changed for this review.

## Checkpoint 16 status (2026-12-08)

All three items are addressed without changing any mesh or the input contract.
`tools/generate_testcases/references.py` produced the new samples.

1. Added `02-edge-vertex/variants/aligned-slice-64x36`: 2,304 analytic samples
   at the evaluation slice's own pixel centres. Every +x ray crosses the surface
   on a mesh edge (z = 1 is a lattice plane). FP64 brute force matches the
   analytic values to 2.2e-16. The random base samples are retained.
2. `small-hole`, `soup-shrink-0.7` and `soup-shrink-0.9` now have FP64 fractional
   references on a 64 x 36 grid of their slices. Points within the
   surface-exclusion distance are dropped; 539, 842 and 804 values lie away
   from 0 and 1.
3. The resolution ablation uses base manifests with `--resolution W H` (fixed
   extent). `res-*` are not used for scaling. See `docs/REPORT.md`.

## 1. Case 02 reference samples do not exercise its difficult ray intersections

**Observed:** `02-edge-vertex/expected_samples.csv` contains 1,000 random 3D
queries. They are generated independently of the lattice-aligned slice. During
the review check, none of the forward-crossing sample rays met the near-edge
condition at the configured `1e-5` threshold. The aligned slice has a different
query distribution from this CSV.

**Consequence:** Passing the existing CSV check does not establish that either
robustness method handles the intended edge/vertex intersections correctly.
Both methods could pass ordinary queries while failing on the actual heatmap.

**Revisit later:** Retain the random samples, and add queries from the actual
slice, deliberately aligned edge/vertex crossings, and small-offset variants.
Use the octahedron's analytic inside/outside result for expectations. Keep query
origins away from the surface itself: a ray hitting a distant edge is a valid
robustness test even when the query point is not near the surface.

Source: [sample generation](../tools/generate_testcases/generate.py),
`build_base`, case 02 section.

## 2. Open meshes lack saved fractional reference values

**Observed:** `01-typical/variants/small-hole` and
`03-high-boundary/variants/soup-shrink-*` set `expected_samples` to `null`.
All currently saved CSV expectations are 0 or 1. The fractional fields are
illustrated by CPU FP64 preview images, but those images are not numerical
reference files.

**Consequence:** The saved sample checks do not independently validate the
boundary-cone contribution. An implementation that handles closed meshes but
omits that contribution could still pass the available CSV checks.

**Revisit later:** Save a small set of validated FP64 winding values for the
small-hole and shrunken-soup meshes, including values away from 0 and 1.
Evaluate the same effective vertex and query coordinates as the tested GPU
implementation, and apply a predefined surface-exclusion distance. Compare
numerical winding values before color mapping; PNG similarity is insufficient.

Sources: [small-hole manifest](01-typical/variants/small-hole/case.json) and
[shrunken-soup example](03-high-boundary/variants/soup-shrink-0.9/case.json).

## 3. Resolution variants change the physical sampling domain

**Observed:** Resolution generation changes the slice extent as well as the
pixel count. For case 02, the extent is `4 x 4` at 512 squared and
`10 x 5.625` at 2560 x 1440. The review check found approximately 31.1% versus
19.5% of their rays had forward mesh crossings. Case 01 also changes its extent
between square and widescreen resolutions.

**Consequence:** Timings mix query-count scaling with changes in the fraction
of rays traversing the mesh and requiring intersection correction. They cannot
be attributed to resolution alone.

**Revisit later:** Keep the mesh, physical slice center, orientation, and extent
fixed for a query-resolution ablation. Rectangular pixels are acceptable for
this measurement. Keep configurations chosen specifically for exact lattice
alignment as a separately identified robustness experiment if necessary.

Source: [resolution generation](../tools/generate_testcases/extras.py),
`build_resolution`.

## Interpreting later testcase changes

- Distinguish zero-gap unwelding from actual holes. Unwelding is a controlled
  topology workload with the same winding field as the closed mesh; the
  `soup-shrink-*` variants introduce geometric gaps.
- For case 02, measure comparable numerical accuracy and correction cost against
  the paper's robust method. Matching heatmaps are an expected outcome when both
  methods work; record GPU time, retry counts, and fallback frequency as well.
- If a case does not trigger the intended condition, revise it based on a
  documented geometric reason. Keep useful cases where retries provide little
  benefit or are slower, so the evaluation shows the method's limitations too.
- Record testcase revisions and generator parameters with benchmark results so
  results from different input versions are not accidentally compared.

## Checks already completed

The review covered 24 case manifests, all 10 committed meshes, the six Python
source files, and the preview figures. Existing topology metadata matched the
mesh files, the saved expectations agreed with FP64 brute force to a maximum
absolute error of approximately `3.3e-16`, and the committed geometry reproduced
from its generator functions. Python syntax and branch whitespace checks passed.

The four ignored scaling meshes were not regenerated, and no full preview
regeneration or Vulkan benchmark was performed. These checks do not establish
that either GPU robustness strategy succeeds on the difficult intersections.
