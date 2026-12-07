# Project handoff

Updated 2026-12-07 after checkpoint 12. Inspect Git status/history before resuming.

## Git and user preferences

- Branch: `feat/coding`.
- Checkpoint 5: `bf5815a`, `feat: add Vulkan brute-force winding numbers`.
- Checkpoint 6: `86b4c98`, `feat: add winding-number heatmap viewer`.
- Checkpoint 7: `e21776e`, `feat: add interactive winding slice slider`.
- Checkpoint 8: `bd9b020`, `feat: add Vulkan acceleration structures and ray queries`.
- Checkpoint 9: `a859c37`, `feat: add paper-base winding numbers and heatmaps`.
  The user confirmed the pending approval; only its saved snapshot was committed.
  All later working-file hashes were verified unchanged after the commit.
- Checkpoint 10: `884aec3`, `fix: stabilize FP32 boundary cone angles`.
  Its saved snapshot was committed separately; later working files were preserved.
- Checkpoint 11: `ae3c42a`, `feat: add paper robustness correction`.
  The user explicitly requested committing the completed checkpoint 9-11 batch.
  No source or executable was rolled back while forming those commits.
- Checkpoint 12: `feat: add bounded Vulkan ray retries`. The user approved this
  exact title; its source, tests and documentation are committed together.
  Inspect Git history for its hash. The earlier title-approval preference still
  applies to future commits unless a later instruction delegates that choice.
  Do not request approval again for checkpoints 9-12.
- Separate local source snapshots preserve the earlier states:
  `results/checkpoint10/checkpoint9-source/` (29 files) and
  `results/checkpoint11/checkpoint10-source/` (32 files), each with SHA256
  manifest and tracked diff. These are ignored development artifacts and are
  not build inputs. They were used to preserve separate checkpoint commits.
- Standard executable paths are unchanged: `build/msvc/bin/Debug/winding_lab.exe`
  and the corresponding Release path. Both contain checkpoint 12. No app was
  left running after verification. Historical `build/slider-msvc` output is older.
- Work incrementally. Future roadmap items are context, not blanket approval
  to implement all remaining features. Testcase changes remain deferred.

## Current implementation

Checkpoints 1-8 provide Vulkan setup, validated OBJ/JSON/CSV inputs, compute
smoke checks and presentation, FP32/optional FP64 Vulkan brute force, static and
live heatmaps with a slice slider/cancellation, and static BLAS/TLAS with all-hit
ray queries. FP64 references promote the same effective FP32 vertices/queries.

Checkpoint 9 adds `paper_base`: signed crossings minus boundary cones. It
preserves indexed boundary multiplicity, including unwelded and non-manifold
data. Checkpoint 10 stabilizes its FP32 angle denominator, nearly parallel cross
products, and reverse-edge arithmetic. **The base mode still intentionally has
no local correction and retains the original singular NaN.** See PAPER_BASE.md
and NUMERICAL_STABILITY.md for the historical measurements.

Checkpoint 11 adds `paper_robust`: indexed incidence CSR, GPU patch selection,
closed auxiliary winding correction, retained-ray recount, common-cone chain
cancellation before singular-angle evaluation, and bounded direct GPU fallback.
The port uses FP32 with the checkpoint 10 kernel. It has explicit GPU choices:
a 64-face patch limit, 65,536-candidate cap, a scale-relative proximity guard
segment (needed because Vulkan can omit t=0), and full GPU direct evaluation
for proximity, overflow, incomplete traversal or unresolved closure. The normal
auxiliary winding must be within 0.001 of an integer. This is not a claim of the
paper reference implementation's general exactness guarantee.

The known query `(4.8000001907348633,0,0)` now returns **1**, matching reference 1,
using six selected faces, common-chain cancellation, and **no whole-mesh fallback**.
Its flags are 1068 (4+8+32+1024). Its `auxiliary_winding` diagnostic is NaN because
the combined-chain expression was used; its primary `w` is finite and valid.

Result/scratch GPU buffers are bounded by the active query batch and guarded
after each batch. Geometry, AS, incidence metadata and pipelines persist across
live updates. Window-owned `HeatmapData.resource_owner` keeps each evaluator
alive through field use and destroys it before the Vulkan context. CPU topology
preprocessing and test-only oracles are not timed winding methods. All production
winding, correction and fallback computations run on Vulkan.

Checkpoint 12 adds `ray_retry`: a deterministic ordered schedule of up to eight
additional directions, fresh ray counts/cones, and direct GPU fallback. It uses
manifest settings when present, otherwise documented two-direction defaults.
The same proximity guard and surface-angle kernel are shared with `paper_robust`;
the variant builds no incidence table or local patches. Numerical warnings 4/8
retry while budget remains; incomplete traversal 1/2 and proximity 16 fall back
immediately. Rejected partial cones are never accepted. Earlier warnings remain
history, while current-attempt flags decide whether a later ray is acceptable.
Successful queries skip subsequent attempts on the GPU. Host passes are still
scheduled conservatively and include empty-pass overhead. See RAY_RETRY.md.

## Commands

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --ray-retry --case testcases/03-high-boundary/case.json --compare-fp64 --output results/ray-retry.csv
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method ray_retry --case testcases/02-edge-vertex/case.json --resolution 64 36 --compare-fp64
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method ray_retry --interactive --case testcases/02-edge-vertex/case.json --resolution 64 36
```

The new viewer label is RETRY; `paper_robust` remains available with ROBUST.
`--heatmap` without `--method` still uses brute force. `paper_base` remains an
uncorrected diagnostic. Existing CSV schemas are unchanged. Retry CSVs use
`retry_flags,primary_flags,last_flags,attempts,retries,direction_index,` plus
candidate/fallback and last-attempt hit counts. Index 0 is primary, positive
indices are scheduled retries, and -1 means direct fallback. Flags preserve
warning history; bit 256 marks a final invalid value. Retry flags 32/128/1024
mean accepted-after-retry/exhausted/actually-retried and differ from patch flags.

## Verification

- Standard Debug and Release builds and all **35 enabled CTests** passed on the
  RTX 3050 Ti Laptop GPU, with zero Vulkan validation errors/warnings. Robust and
  heatmap SPIR-V validated for Vulkan 1.3, as did the retry shader. Both compared
  shaders have only Shader and RayQueryKHR capabilities, with no Float64 feature.
- New retry tests independently check an open square with changed crossing count
  and a newly required cone (`w=1/6`, accepted cone winding `-1/6`), open/closed
  singularities, signed non-manifold triangles, primary acceptance, zero/maximum
  retry budgets (up to nine actual attempts), repeated bad directions, prefix
  limits, explicit truncation/proximity fallback, detected surface invalidity,
  partial batches, guards, cancellation/reuse and real testcase points.
- Retry saved sets all passed: 240 typical, 1,000 octahedron and 240 unwelded.
  Typical and unwelded each use exactly two extra main rays (242 total) and no
  direct fallback. The original unwelded NaN is accepted on direction 1, after
  one retry, giving `w=1` and flags 1064 (8+32+1024). Its `last_flags=0`, primary
  flags=8, fallback_faces=0. All 57,600 boundary records remain.
- The 32 x 18 aligned octahedron retry field has 148 one-retry queries, 724 main
  rays, no fallback, and all 576 analytic samples pass. Debug and Release pair
  CSVs match FP64. Final slider exports contain 576 zero values at effective
  z=2.2, all accepted on their primary direction. Existing robust/base viewer
  and CSV checks still pass after the common helper extraction.
- Raw retry/reference MAE/max: unwelded `2.1575e-8`/`1.7881e-7`, typical
  `3.8118e-17`/`2.2204e-16`; 32 x 18 small-hole `8.0218e-9`/`9.9727e-8`, shrunken
  soup 0.7 `7.1439e-8`/`5.0303e-7`. All are finite with 100% classification on
  those raw sets. The two open slices used primary rays only. Outputs/logs are
  under ignored `results/checkpoint12/`, and GUI captures/CSVs under
  `build/msvc/tests/paper-captures/{Debug,Release}/`. Six new CLI rejections passed.
- Losslessly converted retry pair/slider captures under `results/checkpoint12/`
  were visually inspected; the pair fields agree and the final outside plane
  is uniformly zero. No executable is left running.

### Retained checkpoint 11 baseline checks

- CPU tests verify incidence/orientation, multiplicity, cancellation,
  non-manifold and repeated-index metadata. GPU tests check analytic open
  vertex/edge and closed vertex/shared-edge correction, integer auxiliary values,
  repeated/reversed sheets and signed non-manifold boundaries, partial batches,
  result/scratch guards, cancellation/reuse, forced patch/candidate overflow and
  GPU direct fallback, detected surface invalidity, the original NaN, and the
  aligned octahedron. Independent test-only CPU surface double atan2 references
  use no local patch identity.
- The old precision regression still confirms that `paper_base` reports its
  singular query as NaN, and rejects the old checkpoint 9 precision kernel.
  This behavior is separate from the new corrected mode.
- Robust saved sets all passed: 240 typical, 1,000 octahedron, and **240/240
  unwelded**. Unwelded raw MAE versus GPU FP64 is `2.1575e-8`, max `1.7881e-7`,
  classification 100%, two patches (largest six faces), zero direct fallbacks.
  Typical had two patches (largest 22), zero fallback, max error `2.22e-16`.
- A 32 x 18 aligned octahedron slice needed 148 local patches (largest 20), no
  direct fallback, and all 576 analytic queries passed. Pair CSVs matched FP64
  in Debug and Release. The final live CSVs contained 576 finite zero-valued
  points at effective z=2.2, with two displayed updates and one cancelled job.
- Additional 32 x 18 robust/reference slices: shrunken-soup-0.7 raw MAE
  `7.1439e-8`, max `5.0303e-7`; small-hole raw MAE `8.0218e-9`, max `9.9727e-8`.
  Both had all 576 finite pairs, 100% classification, and no patch/fallback.
- Six invalid CLI combinations were rejected. Unwelded effective coordinates,
  initial ray counts/barycentric warning counts, and FP64 references match the
  checkpoint 10 export. All 57,600 boundary records remain; datasets are untouched.
- Captures `results/checkpoint11/robust-pair.png` and `robust-slider.png` were
  inspected after lossless PPM conversion. Raw exports/logs are in ignored
  `results/checkpoint11/` and `build/msvc/tests/paper-captures/{Debug,Release}/`.

## Limits and next work

Completely omitted closed-mesh hits may still have no diagnostic; the guard
segment is not a complete point-to-mesh distance test. On-surface winding has no
unique off-surface value, and an undetected surface configuration can return a
finite value. Distance-based exclusion and final experiment metrics remain
pending. No 1080p/16.6 ms, warm speedup or 256 MiB overhead target is certified.
Per-tile submissions/fence waits still prioritize correctness and cancellation.

Checkpoint 13 is the distance-based surface filter and final numerical evaluation
harness, using the per-query correction/retry/fallback statistics now available.
All three computational research methods exist. Remaining proposed work is in
ROADMAP.md, including the 3D mesh with a translucent slice plane and error views
at checkpoint 14. Those views are not implemented yet.

Do not regenerate or edit testcases. The user deferred the concerns in
`testcases/REVIEW_NOTES.md`: saved CSVs are not the deliberately aligned stress
set, unwelding preserves geometry, fractional cases need references, and
resolution variants change physical extents. Revisit suitability after both
compared research implementations exist.
