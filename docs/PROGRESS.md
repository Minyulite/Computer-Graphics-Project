# Project handoff

Updated 2026-12-07 after checkpoint 9. Check Git status/history before resuming.

## Git and user preferences

- Branch: `feat/coding`.
- Checkpoint 5: `bf5815a`, `feat: add Vulkan brute-force winding numbers`.
- Checkpoint 6: `86b4c98`, `feat: add winding-number heatmap viewer`.
- Checkpoint 7: `e21776e`, `feat: add interactive winding slice slider`.
- Checkpoint 8: `bd9b020`,
  `feat: add Vulkan acceleration structures and ray queries`.
  The user approved this exact title; the commit was made before checkpoint 9.
- Checkpoint 9 is implemented and verified, but uncommitted. Approval of a new
  commit title is required before committing it. Do not infer approval from the
  earlier checkpoint 8 title.
- Use the standard `build/msvc/bin/Debug/winding_lab.exe` path in instructions.
  Both standard Debug and Release builds include checkpoint 9. No executable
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

- Standard Debug and Release builds passed. All 23 enabled CTests pass in each
  configuration (the two initially failing Debug fixtures passed after fixing
  test state reset and capture-directory setup). GPU/window runs reported zero
  Vulkan validation errors/warnings. New paper-base and modified heatmap SPIR-V
  passed `spirv-val --target-env vulkan1.3`.
- Independent test-only CPU double `atan2` checks cover fractional open/closed,
  reversed/weighted, unwelded and seeded random soups. Tests also cover partial
  groups, tiled accumulation, cancellation/reuse, output guards, invalid inputs,
  candidate truncation and cone singularity. UI integration checks cover paired
  paper/reference and live resize/slider/capture. Six invalid CLI combinations
  were rejected. Debug/Release paired CSVs matched FP64 and final slider CSVs
  contained 576 zero-valued points on the outside plane at effective `z=2.2`.
- All 240 typical and 1,000 edge/vertex saved samples passed raw expected-value
  checks and agreed with GPU FP64. These saved samples do not certify robustness.
- **Large unwelded primary case fails**: 239/240 finite results, finite-pair MAE
  about `5.085e-5`, max error `0.003735`, classification agreement `99.5833%`.
  One singular cone is NaN. The CLI correctly failed the saved-sample gate and
  exported `results/checkpoint9-unwelded.csv`. Do not hide this limitation.
- A 32 x 18 small-hole slice had MAE `3.123e-6` and max error `0.0001655`.
  A 32 x 18 shrunken-soup-0.7 slice had MAE `1.478e-4`, max error `0.003505`,
  and **no warning flags**. Both classified identically to FP64. Finite cone
  error needs investigation alongside the original paper correction. Barycentric
  warnings cannot detect all cone errors or entirely omitted ray hits.
- NaNs are magenta; palette clips only displayed finite values. Exports and
  numerical metrics retain raw values. Slice comparison exits are diagnostic;
  a zero exit does not certify accuracy. No near-surface distance exclusion yet.
- Lossless GPU-capture conversions were inspected: `results/checkpoint9-pair.png`,
  `checkpoint9-shrunken-soup.png`, and `checkpoint9-slider.png`. Raw PPMs/CSVs/logs
  are under ignored `results/` and `build/msvc/tests/paper-captures/{Debug,Release}`.
- Conservative tiles and per-tile CPU fence waits prioritize correctness and
  cancellation. No 1080p/16.6 ms, warm speedup, or 256 MiB overhead claim is valid.

## Next work

Implement and independently verify the paper's original local robustness
correction and investigate finite cone precision on large boundaries. Then add
bounded direction retries with recomputed cones and a defined fallback. Remaining
evaluation work includes distance-based surface exclusion, paired research
method views, error maps, fair warm GPU timing, memory accounting, and final
full-workload measurements. Existing live mode is a preview, not a certified
full-resolution real-time result.

The user has deferred dataset changes; do not regenerate or edit testcases.
`testcases/REVIEW_NOTES.md` records concerns: saved CSVs are not the aligned-ray
stress set; unwelding preserves geometry; fractional cases need references;
and resolution variants change physical extents. The new measured limitations
are recorded here and in `docs/PAPER_BASE.md`, with testcase files untouched.
