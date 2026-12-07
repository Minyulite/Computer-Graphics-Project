# Project handoff

Updated 2026-12-07 after checkpoint 10. Check Git status/history before resuming.

## Git and user preferences

- Branch: `feat/coding`.
- Checkpoint 5: `bf5815a`, `feat: add Vulkan brute-force winding numbers`.
- Checkpoint 6: `86b4c98`, `feat: add winding-number heatmap viewer`.
- Checkpoint 7: `e21776e`, `feat: add interactive winding slice slider`.
- Checkpoint 8: `bd9b020`,
  `feat: add Vulkan acceleration structures and ray queries`.
  The user approved this exact title; the commit was made before checkpoint 9.
- Checkpoints 9 and 10 are implemented and verified, but uncommitted. A title
  `feat: add paper-base winding numbers and heatmaps` was proposed for checkpoint
  9; the user has not approved it. Approval of commit titles is still required.
  Do not infer approval from the earlier checkpoint 8 title. A local checkpoint
  9 source snapshot is at `results/checkpoint10/checkpoint9-source/` (29 files,
  SHA256 manifest, tracked diff), so its state is preserved separately.
- Use the standard `build/msvc/bin/Debug/winding_lab.exe` path in instructions.
  Both standard Debug and Release builds include checkpoint 10. No executable
  was left running after the verification runs. Historical `build/slider-msvc`
  output is older; it was only a workaround for an earlier locked executable.
- Work incrementally. Do not infer authorization to implement every remaining
  research feature from an instruction to finish a checkpoint.

## Current implementation

Checkpoints 1-8 provide Vulkan/device setup, validated OBJ/JSON/CSV inputs,
compute smoke checks, a compute-image window, FP32 and optional FP64 Vulkan
brute force, static/paired heatmaps, a live slice slider, and static BLAS/TLAS
with all-hit compute ray queries.

Checkpoint 9 adds the **uncorrected base formula**, `paper_base`: signed ray
crossings minus boundary-cone winding. Indexed directed-edge imbalance and
multiplicity are preserved, including unwelded/non-manifold inputs. A persistent
`PaperEvaluator` caches geometry, AS, boundary, and pipeline across live updates.
The window owns its GPU producer so it dies before the Vulkan context.

Checkpoint 10 fixes large finite FP32 cone errors. The direct denominator
cancelled near antipodal directions and was not evaluated symmetrically under
edge reversal. The shader now uses an equivalent rationalized tangent/cross
form, FMA product residuals, and canonical endpoint arithmetic with orientation
as a sign. No FP64 shader feature, input/ray perturbation, welding, or reduction
of the 57,600-record boundary workload was introduced. See
`docs/NUMERICAL_STABILITY.md` for the derivation and before/after evidence.

Commands from the repository root:

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --paper-base --case testcases/02-edge-vertex/case.json --compare-fp64
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method paper_base --case testcases/02-edge-vertex/case.json --resolution 64 36 --compare-fp64
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --method paper_base --interactive --case testcases/02-edge-vertex/case.json --resolution 64 36
```

`--heatmap` without `--method` still uses brute force. The original paper
robustness correction and our retry variant are **not implemented**. Do not
label `paper_base` as `paper_robust`. All timed winding methods run on Vulkan.
FP64 brute force remains a numerical reference on promoted effective FP32 inputs,
not another main research comparison. See `docs/PAPER_BASE.md` for the formula,
CSV flags, timing scope, and run instructions.

## Verification and unresolved numerical issues

- Standard Debug and Release builds passed. All 24 enabled CTests pass in each
  configuration. GPU/window runs reported zero Vulkan validation errors/warnings.
  Paper-base SPIR-V passed `spirv-val --target-env vulkan1.3`; its only capabilities
  are Shader and RayQueryKHR. Checkpoint 9's heatmap SPIR-V also validated.
- New `paper_precision_gpu` independently checks thin cones, axial/oblique rays,
  three scales, direction reversal/scaling, orientation reversal, all 239 finite
  unwelded saved samples, and eight open-soup points including the old largest
  errors. It requires the exact singularity to remain invalid. The same new test
  rejects the checkpoint 9 shader (`0.231185` versus approximately zero on the
  first thin fixture); it passes with the new shader. CPU double surface `atan2`
  references do not use the new cone algebra. See `tests/paper_precision_gpu_tests.cpp`.
- Independent test-only CPU double `atan2` checks cover fractional open/closed,
  reversed/weighted, unwelded and seeded random soups. Tests also cover partial
  groups, tiled accumulation, cancellation/reuse, output guards, invalid inputs,
  candidate truncation and cone singularity. UI integration checks cover paired
  paper/reference and live resize/slider/capture. Six invalid CLI combinations
  were rejected. Debug/Release paired CSVs matched FP64 and final slider CSVs
  contained 576 zero-valued points on the outside plane at effective `z=2.2`.
- All 240 typical and 1,000 edge/vertex saved samples passed raw expected-value
  checks and agreed with GPU FP64. These saved samples do not certify robustness.
- **Large unwelded primary case still fails due to one exact singularity**:
  239/240 finite results, finite-pair MAE now `2.167e-8`, max error `1.788e-7`,
  classification agreement still `99.5833%`. Old MAE/max were `5.085e-5`/`0.003735`.
  Effective query `(4.8,0,0)` remains NaN with flags 12 (4 singular cone + 8 edge
  warning), versus reference 1. The CLI correctly fails the raw saved-sample
  gate and still exports `results/checkpoint10/unwelded.csv`.
- A 32 x 18 small-hole slice now has MAE `8.014e-9`, max error `9.973e-8`.
  A 32 x 18 shrunken-soup-0.7 slice now has MAE `7.213e-8`, max error `5.743e-7`
  (old MAE `1.478e-4`, max `0.003505`). Both have 576/576 finite values and 100%
  classification agreement. Inputs, ray counts, near-edge counts, and FP64
  references match the checkpoint 9 CSVs exactly. New exports/logs are in
  `results/checkpoint10/`; the old checkpoint 9 outputs remain available.
- NaNs are magenta; palette clips only displayed finite values. Exports and
  numerical metrics retain raw values. Slice comparison exits are diagnostic;
  a zero exit does not certify accuracy. No near-surface distance exclusion yet.
- Lossless GPU-capture conversions were inspected: `results/checkpoint9-pair.png`,
  `checkpoint9-shrunken-soup.png`, and `checkpoint9-slider.png`. Raw PPMs/CSVs/logs
  are under ignored `results/` and `build/msvc/tests/paper-captures/{Debug,Release}`.
- Conservative tiles and per-tile CPU fence waits prioritize correctness and
  cancellation. No 1080p/16.6 ms, warm speedup, or 256 MiB overhead claim is valid.

## Next work

Checkpoint 11: implement and independently verify the paper's original local
robustness correction. The exact cone/ray singularity remains a required fixture;
do not replace NaNs by zero or silently perturb queries. Reuse the stable cone
arithmetic for both baseline and future retries. Remaining proposed checkpoints
are recorded in `docs/ROADMAP.md`, including the requested 3D mesh-and-plane view
at checkpoint 14. They are planning context, not blanket implementation approval.
Existing live mode is a preview, not a certified full-resolution real-time result.

The user has deferred dataset changes; do not regenerate or edit testcases.
`testcases/REVIEW_NOTES.md` records concerns: saved CSVs are not the aligned-ray
stress set; unwelding preserves geometry; fractional cases need references;
and resolution variants change physical extents. The new measured limitations
are recorded here and in `docs/PAPER_BASE.md`, with testcase files untouched.
