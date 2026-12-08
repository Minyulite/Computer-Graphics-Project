# Project handoff

## Latest continuation snapshot (2026-12-08, supersedes older status below)

- Active user request: "Let's optimize as much as you can. Then please complete
  everything in one go." Latest messages ask for status, then "Source code is
  finished already right?" These are status questions, not cancellation. Answered
  in commentary: core Vulkan/optimization code implemented; all 52 tests pass
  Debug + Release; final results/report/videos/page/package/commit remain. Continue
  the task; do not restart core coding or end it as if the whole project is done.
- HEAD remains 831e0f2, branch feat/coding. All current changes are ours and
  uncommitted. No commit title approval requested for this final batch yet. User's
  earlier preference requires exact title approval before commit. No push/publish
  authorized separately. Do not invent peer evaluations or claim an oral defense.
- FINAL C++/GLSL is frozen and tested: cooperative compacted surface fallback;
  per-phase specialized pipelines; 4096 requested ray queries; up to65536 query
  readback blocks; separate bounded patch tiles; CSR edge ownership preserving
  multiplicity/degenerate repeated vertex handling; only scratch guards copied;
  squared double reach and one sqrt. Runtime paths unchanged build/msvc/bin/{Debug,
  Release}. Source hashes recorded by experiment runner; no further core edits
  unless a real failure requires them. Duplicate fallback geometry is working
  overhead, not excluded input mesh. CPU does scheduling/aggregation, angles stay GPU.
- FINAL validation: Release52/52 (84.17s), Debug52/52 (136.34s). Full LastTest logs
  saved results/final-validation/{release,debug}-ctest.log. New direct fallback
  oracle/order/partial-tiles/surface-NaN test and corrected partial/readback grouping
  tests included. SPIR-V validates for Vulkan1.3. Report synthetic image tests
  pass (eligible invalid magenta, exclusion grey, fully excluded plots render).
- Exact CSV before/after proof: results/optimized-checks/before-after.json, six
  2304-query closed/high-boundary robust/retry/brute exports: every numeric column
  unchanged vs results/checkpoint15-before. Main optimization measured evidence
  results/final-performance/{typical,aligned}-1080p.json (readback16K, BEFORE the
  final64K/guard-only tweak): typical robust/retry6.7443/4.8110ms GPU,
  wall305.2/176.5ms; aligned67.7865/6.2726ms GPU, wall291.8/163.5ms. Fingerprints
  match baseline. Before values results/audit-20261208:223.29/212.43ms typical,
  2298.66/1975.06ms aligned. Do not claim 60 new paired slices/sec from GPU times.
- ACTIVE experiment session **75277** (write_stdin poll). Results folder
  **results/checkpoint16/20261208-173939**. Last count21 completed accuracy runs,
  all passed, no benchmarks yet; moving through 02 aligned cases. Final compiled
  source is what this run measures. Original session21911 interrupted, own child
 9300 safely stopped; run resumed with binary SHA verification and existing
  records skipped. Sources: tools/checkpoint16/run_experiments.ps1 now has
  -ResumeFrom; per-scale slice accuracy defaults16x9 (explicitly recorded), full
  saved samples unchanged; primary accuracy64x36 and base accuracy ladder through
 256x144 unchanged. Timed scaling always64x36; timed resolution ladder goes to
 1920x1080 with1min step/3min fullres budget, always>=1 warmup, skipped steps
  labelled estimates. Expensive million-face FP64 runs take minutes; do not launch
  competing GPU work or rebuild while this session runs.
- Resume command (after checking no own orphan app is left): set PYTHONPATH to
  absolute build/report-deps; MPLCONFIGDIR to absolute build/matplotlib-cache;
  powershell -ExecutionPolicy Bypass -File tools/checkpoint16/run_experiments.ps1
  -SkipBuild -ResumeFrom results/checkpoint16/20261208-173939
  -StepBudgetMinutes 1 -FullResolutionBudgetMinutes 3.
  ExecutionPolicy forbids direct &script; use this process-only bypass. No global
  policy changed. Runner hashes source/binary and records GPU startup telemetry.
- All scaling meshes generated:100K/1M tube,131K/2M octahedron; CPU expectations
  verified. Added --skip-previews to generate.py/extras to avoid huge redundant
  CPU fields. No tracked testcase or preview content changed; large OBJs ignored.
- Fixed make_report.py: device-local overhead excluding mesh in decimalMB;
  throughput and BF speedup; explicit warmup and raw-invalid columns; eligible
  invalid magenta distinct from excluded grey; fully invalid/empty scale handling;
  boundary sweep symlog retains actual zero instead of plotting zero as one.
  Report runner can resume; selected scaling accuracy grid is16x9, must be stated
  clearly in final report (primary and timing grids unchanged).
- Dependencies ONLY under build/report-deps, global Python untouched: numpy2.4.6,
  matplotlib3.11.2, Pillow13.0.0, reportlab5.1.3, PyMuPDF2.2 (includes extra ML deps).
  tools/requirements-report.txt pins first four. Set PYTHONPATH before plotting.
  PyMuPDF import `pymupdf`, open/render PDF normally. ffmpeg is installed on PATH.
- Portable **Tectonic0.17.0** at build/tools/tectonic/tectonic.exe, official release
  downloaded with published SHA digest check; provenance build/tools/tectonic-provenance.json.
  Set TECTONIC_CACHE_DIR=absolute build/tectonic-cache. Network escalation for
  compiler/dependency downloads approved. Actual ACM acmart probe compiled:
  build/tex-probe.pdf,1page, text extracted successfully with PyMuPDF. Compilation
  cache is populated; future builds can use --only-cached. System pdflatex,
  pandoc, renderdoccmd absent. No RenderDoc capture produced; cannot fake one.
- Primary paper downloaded to build/research/winding-paper.pdf (SHA256
  4d6c3c9e9b4586a2d16e76f4bd269a35eb759b14d9d84d9a7083cf636f14a5eb), extracted
  build/research/winding-paper.txt. Verified8pages, ACM TOG45(4),Article41,July2026,
  Xie/Hafner/Wojtan, DOI10.1145/3811339. Primary PDF read via terminal (web tool
  failed): https://research-explorer.ista.ac.at/download/22241/22249 . Checked
  robustness section: local auxiliary closed patch, near-intersection direct eval,
  random direction heuristic no guarantees. Van Oosterom-Strackee citation
  verified PubMed6832789:1983,BME30(2),125-126,DOI10.1109/TBME.1983.325207.
- **Written but incomplete:** docs/report/report.tex (~2500words ACM sigconf,
  nonacm, report narrative). It requires data.tex, tables.tex and assets under
  docs/assets, none generated yet. No final report PDF/page/video/package exists.
  Main report placeholders: TypicalRobust,TypicalRetry,AlignedRobust,AlignedRetry,
  TypicalRobustWall,TypicalRetryWall,NativeMemory,AccuracyPassed,AccuracyRows,
  AccuracyFailed,RunIdentifier. Need generated macros/table data from FINAL run.
  Assets referenced: pipeline.png,three-comparisons.png,resolution_scaling.png,
  sweep_01-typical.png,sweep_03-high-boundary.png. Report still needs explicit
  scaling accuracy16x9 note and verified final measurements; don't ship old draft
  docs/REPORT.md as finished. Compile working dir docs/report, --outdir .. to
  produce docs/report.pdf; inspect page images and keep4-6pages, fix layout.
- **Planned, not written yet:** tools/finalize_submission.py to collect run JSON/
  tables and generate/freeze selected evidence under docs/results, generate
  data.tex/tables.tex, original pipeline/before-after/triptych plots, replace
  docs/REPORT.md with real results, create docs/index.html static project page,
  presentation slides PDF and notes/Q&A, generate actual GPU captures/media,
  package release under ignored dist. tools/build.ps1 (one-command configure/build/
  optionalTest) and .gitignore /dist added; script syntax parses, not run yet.
- Media plan: after GPU benchmark run completes, generate slice sweep images
  using --viewer --hidden --frames2 --capture on derived manifests under build/
  (asset paths MUST be relative, loader rejects absolute). Use os.path.relpath to
  original mesh and expected CSV; no source dataset mutations. Compose actual
  captures into60-90s and30s videos with ffmpeg, captions, optionally Windows
  System.Speech narration. Explicitly label offline sampled sweep, not60fps
  timing. Use reportlab for10-slide presentation PDF and speaker notes. These are
  course deliverables; live Q&A/peer assessment and any needed final human review
  remain human actions. Source license has not been chosen by authors; retain
  existing license/ethics records, don't choose a source license automatically.
- When all artifacts/checks are concrete, update README/ROADMAP/PERFORMANCE/
  PROGRESS/AI_USE + asset attribution. Ask exact final commit title once (prior
  user requirement), optionally local v1.0 tag only after approved committed code.
  No Git commits/pushes/tags/publication have happened in this optimization task.

## Active completion request (Codex, 2026-12-08)

The user requested optimizing as much as possible and completing all remaining
work in one sustained run. Commit titles still need approval before commits;
do not push/publish or invent peer assessments. The audit of HEAD 831e0f2 passed
all 51 Release tests and new aligned/fractional references. Native 1080p before
changes: typical robust/retry 223.29/212.43 ms GPU; aligned 2298.66/1975.06 ms.
Evidence is ignored results/audit-20261208; no source changes during audit.

Current uncommitted optimization: cooperative stable direct_fallback shader
evaluates faces in parallel but folds angles in original Kahan order. Corrected
methods compact observed GPU fallback flags once per job and use a persistent
BruteForceEvaluator cooperative variant. Duplicate fallback geometry counts as
working overhead. Core four GPU regression tests pass. Phase-1 full-resolution
measurements: typical robust/retry 35.47/26.56 ms, aligned 325.97/24.92 ms; same
fingerprints as before, fallback cost about 1 ms. Saved under optimized-phase1.

Latest optimization: up to 65,536-query readback blocks, independent of 4,096-
query ray tiles (67,108,864 candidate-work budget) and bounded patch tiles
(16,777,216 operations). Shader slot base/end prevent padded invocations from
overlapping adjacent tiles, including nonmultiples of 64 (873). Robust reserved0/1;
retry push grows to 56 B. Independent tiles share phase barriers/timestamps.
Per-phase specialization pipelines prune unused paths. Robust patch edge weights
scan vertex CSR, deduplicating repeated vertex incidences, while preserving face
ownership and accumulation order. Query reach uses a double squared maximum
and one sqrt instead of millions of hypot calls. Read back scratch guards only.

New cooperative fallback and partial-tile/readback-group tests pass. All 52
Release tests pass on the FINAL source (84.17s), logs copied into ignored
results/final-validation/release-ctest.log. Debug final suite is running session
87469 (build 9297 completed). A previous 52 Debug suite also passed before the
final scratch-readback optimization. Six before/after 2304-query CSV comparisons
match ALL numerical columns exactly: results/optimized-checks/before-after.json.
Fullres intermediate measurements (readback16K, before final64K/guard-only change):
typical robust/retry 6.7443/4.8110 ms GPU, wall305/176ms; aligned67.7865/6.2726ms,
wall292/163ms. Value fingerprints match before optimization, including surface
NaNs (raw benchmark, no distance exclusion). Evidence results/final-performance.
Need actual FINAL measurements and experiments; do not claim 60 new slices/s
from GPU-only times. CPU/readback still costs much more.

Plot/PDF dependencies installed **only** to build/report-deps via pip with
approved network escalation. Set PYTHONPATH to that absolute folder when using
matplotlib/reportlab/Pillow (system Python has no matplotlib). ffmpeg is on PATH;
Portable Tectonic 0.17 downloaded into build/tools/tectonic from official GitHub;
digest/provenance recorded, cache build/tectonic-cache. ACM acmart probe compiled
successfully to build/tex-probe.pdf. Set TECTONIC_CACHE_DIR to workspace path.
PyMuPDF install still running session69800 (future2.2 includes extra dependencies).
ffmpeg is on PATH; renderdoccmd unavailable. No source-level license
choice yet; don't invent permission/legal choices. All final numeric claims must
come from actual runs. Need fix report memory field and cold/warm labeling,
run experiment scripts (possibly budget scale/fullres high-boundary work), make
figures + ACM report/PDF + local project page + demo video/release package as far
as tooling permits. Human Q&A/peer evaluations cannot be completed by the agent.
Scaling meshes all generated and CPU sample checks passed. Added --skip-previews
to scaling generator to avoid billions of redundant CPU preview queries; default
behavior unchanged. No testcase tracked inputs changed. Report generator now
uses device-local overhead excluding input mesh, explicit warmups, throughput
and BF speedup; skipped budgets keep at least one warmup; invalid heatmap values
magenta and excluded surface pixels grey. Need exercise generated figures.
Added tools/build.ps1 one-command build and report requirements. Full experiment
runner should run only after final Debug tests finish, with PYTHONPATH and
MPLCONFIGDIR set inside build, -SkipBuild -StepBudgetMinutes 1
-FullResolutionBudgetMinutes 3 (or reasonable budgets). It records source hashes.

Updated 2026-12-08 during checkpoint 15. Inspect Git status/history before resuming.

The first checkpoint 15 handoff was pushed as `6149e9d` ("Unfinished checkpoint")
when the previous session ran out of tokens. Work continued from that commit.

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
- Checkpoint 12: `8bf5296`, `feat: add bounded Vulkan ray retries`. The user approved this
  exact title; its source, tests and documentation are committed together.
  Inspect Git history for its hash. The earlier title-approval preference still
  applies to future commits unless a later instruction delegates that choice.
  Do not request approval again for checkpoints 9-12.
- Checkpoint 13: `50ab9bf`, `feat: add shared winding accuracy evaluation`. The user
  approved this exact title; its source, tests and documentation are committed
  together. Inspect Git history for its hash. Do not request approval again
  for checkpoints 9-13; future commit titles still require approval.
- Checkpoint 14: `b55dcf7`, `feat: add linked 3D winding comparison viewer`. The user
  approved this exact title; source, tests and documentation are committed
  together. Inspect Git history for the hash. Do not request approval again
  for checkpoints 9-14; future commit titles still require approval.
- Follow-up: `5cebab0`, `feat: allow uncorrected winding comparisons` is committed with
  the user's approved exact title. Inspect history for the hash. Do not amend
  the already delivered checkpoint 14 or request this title's approval again.
- Checkpoint 15 code is complete. Its GPU verification and measurements are
  pending one run of `tools/checkpoint15/run_rtx_checks.ps1` on the RTX 3050 Ti
  (the continuing machine has a GTX 1050 Ti without ray queries). Commit titles
  still require the user's approval.

## Checkpoint 15 work in progress

- Saved pre-change Release/no-validation 64 x 36 outputs/logs under ignored
  `results/checkpoint15-before/`. Closed robust/retry/brute compute ms:
  18.617/2.353/38.844, wall 75.524/75.044/131.254; dispatches 440/504/72.
  High-boundary robust/retry/brute compute ms: 5930.742/5352.581/103.433,
  wall 9691.052/10368.296/203.643; dispatches 21182/31862/171. All finite.
  These are cold development diagnostics, not final warm research benchmarks.
- Added MemoryTracker for actual owned VkDeviceMemory sizes by kind and heap,
  input-mesh exclusion, and resettable peaks. Buffer wired; display images and
  frame profiler are wired but their latest changes still need build/testing.
- Submission supports phase markers; DispatchBatch groups up to 64 records.
  ALL_COMMANDS timestamps use the Vulkan submission-order execution dependency.
  QueryWorkspace caches inputs/outputs/staging/scratch and survives cancellation.
- Corrected methods use adaptive edge tiles bounded at 262144 query/edge pairs;
  requested query batch is 1024, ray/patch budgets 16777216 operations. Retry
  stops scheduling after GPU acceptance, and both skip absent direct fallbacks.
  Sparse fallback tile sizes use actual flagged query count. Arithmetic and
  winding GLSL are unchanged. BF now has a persistent evaluator; its latest
  default 2048 x 128 tiling has not yet been tested.
- Early batched/cache versions passed core GPU regressions; the latest UI
  resource preparation/gray LOADING state passed six affected Debug tests.
- Continuation (Claude Code, GTX 1050 Ti + UHD 630 machine): Debug and Release
  now build with MSVC 19.44 and zero compiler errors/warnings, including the
  benchmark/frame-profile/metadata changes. All 10 CPU tests pass in both
  configurations. 51 tests are registered with GPU tests on. The 41 GPU tests
  cannot run there: neither GPU exposes VK_KHR_ray_query/acceleration_structure.
- Added tests: brute force's default 2,048 x 128 tiling over 2,049 queries x
  1,025 faces (18 dispatches, one submission) against the checkpoint 14 tiling
  and the CPU oracle; DispatchBatch limits, invalid phase, worst-case alternating
  phases at limit 256 (257 records, two submissions, interval sums), dispatch
  flag counting and Submission reuse after an abandoned batch.
- Added headless --benchmark (alternating warm cached methods, CPU/GPU/wall,
  isolated allocation pass, JSON), --warmup/--iterations/--dispatch-limit, and
  window --profile. No testcase inputs changed.
- `tools/checkpoint15/run_rtx_checks.ps1` performs the remaining checks in one
  run: all Debug/Release CTests, a before/after build of `5cebab0` with identical
  64 x 36 CSVs required for 3 cases x 4 methods, warm benchmarks on a budgeted
  64x36 -> 480x270 -> 1920x1080 ladder, hidden viewer profiles, `summary.md` and
  a zip. This replaces the earlier ignored `results/checkpoint15-before/` logs,
  which exist only on the first machine and were cold diagnostics.
- `paper_base` now uses the robust/retry batch rule (large query batch, edge tile
  `262144/batch`). The handoff had raised its default query batch to 1,024 but
  kept the `262144/edge_batch` term, capping it at 256 queries per round, so BASE
  was slower than ROBUST/RETRY. The cone order and Kahan carry are unchanged; a new
  GPU test requires bitwise-identical diagnostics against a small tiling.
- Remaining: run the script on the RTX GPU, fix anything it reports, write the
  measured results and full-resolution assessment into PERFORMANCE.md, then
  request approval of checkpoint 15's title.
- Separate local source snapshots preserve the earlier states:
  `results/checkpoint10/checkpoint9-source/` (29 files) and
  `results/checkpoint11/checkpoint10-source/` (32 files), each with SHA256
  manifest and tracked diff. These are ignored development artifacts and are
  not build inputs. They were used to preserve separate checkpoint commits.
- Standard executable paths are unchanged: `build/msvc/bin/Debug/winding_lab.exe`
  and the corresponding Release path. Both contain checkpoint 14. No app was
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

Checkpoint 13 adds headless `--evaluate`: one effective FP32 query set, one
exhaustive FP64 Vulkan point-to-triangle distance mask computed before winding,
and the manifest's FP32 research-method pair against Vulkan FP64 brute force.
Distance <= the prescribed absolute threshold is excluded for both methods.
All queries are still calculated/exported. Reports retain raw and filtered
metrics, invalid counts and all-query/eligible correction/retry/fallback work.
Empty eligible sets and invalid eligible pairs fail; saved reference checks
must also pass when expected values exist. CSV and JSON are exported even when
the numerical check fails, and the CLI returns exit 1. See EVALUATION.md.

Checkpoint 14 adds `--viewer`: a 1280 x 800 two-by-two 3D mesh/plane, first
method, second method and raw absolute-difference view. Camera orbit/zoom/C
reset is independent of the winding revision. The slider requests an offset;
the plane and all fields stay on the last completed offset until both methods
finish. Slice work cancels on a newer request; camera motion does not cancel it.
The display uses a separate normalized geometry BLAS/TLAS built once per window,
nearest-surface shading, and depth-tested translucent finite plane. Numerical
methods retain the original effective inputs and cached ray evaluators. Error
scale is fixed, defaults to 1e-4 and can be set with --error-max. The viewer has
no FP64 reference or distance mask; use --evaluate separately. It exports only
the last completed slice with both methods, differences and flags. Legacy
method/precision viewers and their CSV schemas remain available.

The viewer now accepts `--methods` with two distinct choices among brute_force,
paper_base, paper_robust and ray_retry. BASE has its own label, cached evaluator
and raw diagnostic flags. This overrides only the viewer session and export
column names/order; manifests and the evaluation contract still use the three
research methods. All methods retain the current stable FP32 kernels. No source
or dataset is rolled back for this robustness comparison.

## Commands

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --viewer --case testcases/02-edge-vertex/case.json --resolution 64 36
.\build\msvc\bin\Debug\winding_lab.exe --viewer --methods paper_base paper_robust --case testcases/02-edge-vertex/case.json --resolution 64 36
.\build\msvc\bin\Debug\winding_lab.exe --viewer --case testcases/01-typical/case.json --resolution 64 36 --error-max 1e-7 --output results/comparison.csv
.\build\msvc\bin\Debug\winding_lab.exe --evaluate --case testcases/02-edge-vertex/case.json --slice --resolution 32 18 --output results/evaluation-aligned.csv
.\build\msvc\bin\Debug\winding_lab.exe --evaluate --case testcases/03-high-boundary/case.json --output results/evaluation-unwelded.csv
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

## Viewer method-override follow-up verification

- Debug/Release builds and all six comparison tests pass, with zero validation
  errors/warnings. The project now has 47 enabled CTests; this follow-up reran
  the affected comparison checks rather than repeating unrelated algorithm tests.
- A build-tree off-surface open-octant fixture has analytic winding 1/8. BASE
  returns NaN with singular bit 4; ROBUST and RETRY return 1/8. Three pair orders
  per configuration preserve the invalid base/difference, selected CSV columns,
  and an unchanged manifest. Base evaluation is cached like the other ray modes.
- Updated CPU/GPU metadata/render checks cover BASE's fourth method ID/label.
  The CLI rejects 20 invalid combinations, including missing/unknown/duplicate
  methods, duplicate --methods and use without --viewer.
- The actual 64 x 36 BASE/ROBUST octahedron command yields 2,304 matching values;
  all corrected samples match its analytic field. Correction need not change
  already-correct queries. A controlled regression capture at
  `results/base-comparison/base-robust.png` was inspected after lossless encoding.
  Its numerical values and invalid differences were independently verified in
  six Debug/Release exports. Comparison SPIR-V validates for Vulkan 1.3.
- No testcase, winding kernel or formal evaluation contract changed. This
  follow-up is committed with the approved title; checkpoint 15 is next.

## Initial checkpoint 14 verification

- Standard Debug and Release builds and all **46 enabled CTests** passed on
  2026-12-08, with zero validation errors/warnings in successful GPU checks.
  There are eight CPU and 38 GPU tests. Debug total 70.19 s; Release 52.21 s.
- CPU checks cover effective-input display normalization without numerical mesh
  mutation, world-unit slice offsets, orthonormal camera basis, orbit/zoom limits,
  physical aspect, camera hit regions, tiny/resized layouts and invalid metadata.
  The CLI rejects 15 invalid viewer combinations before Vulkan startup.
- GPU fixtures check independent winding/difference palettes, up-v orientation,
  non-finite markers, actual mesh and translucent-plane pixels, camera events
  during an evaluation without cancellation, camera reset, resize, stale-slice
  cancellation and latest publication. Camera events cause no extra winding
  evaluation; the synthetic case has exactly two completed and one cancelled job.
- Actual aligned initial/final CSVs each contain 576 analytic values for both
  methods with correct absolute differences. The final outside plane is effective
  z=2.200000047683716, both fields zero. The four CSVs were independently checked
  in both configurations; Debug/Release exports are byte-identical.
  Losslessly converted captures under
  `results/checkpoint14/` were inspected: original/final plane, matching method
  fields, dark zero difference, synthetic colored/invalid differences, closed
  typical and fragmented soup. Raw tests/captures are also under
  `build/msvc/tests/comparison/{Debug,Release}/`.
- Additional Release/validation runs: typical 64 x 36 (2,304 queries), small-hole
  32 x 18 (576), and shrunken-soup-0.7 32 x 18 (576). Viewer numerical fields and
  coordinates match corresponding `--evaluate` exports exactly (maximum
  difference zero); the viewer CSV difference is the unclipped absolute value.
- Comparison SPIR-V validates for Vulkan 1.3 with Shader/ImageQuery/RayQueryKHR
  capabilities and no Float64 requirement. Winding kernels and testcase files
  are untouched. Frame-time/memory/speedup claims remain unverified.

## Retained checkpoint 13 verification

- Standard Debug and Release builds and all **41 enabled CTests** passed on
  2026-12-08, with zero validation errors/warnings in successful GPU checks.
  There are six CPU tests and 35 GPU tests. Debug total 68.21 s; Release 46.90 s.
- New distance tests use analytic face/edge/vertex and oblique-plane distances,
  reversed orientation, collinear/point faces, tiny/large FP32-effective scales,
  an exact cutoff and its neighboring FP32 values, tiled nearest-face selection,
  65-query partial batches, output guards and post-submission cancellation/reuse.
- Metric tests check raw/filtered denominators, eligible NaNs, non-finite
  reference/errors, empty sets, strict classification ties, inclusive numerical
  target boundaries, and distinct patch/retry work aggregation.
- GPU integration and CLI tests verify the shared mask, raw retained surface
  invalidity, successful filtered metrics, independent saved-reference failure,
  all-excluded failure with JSON nulls, export retention, actual exit codes and
  eight rejected CLI combinations. Synthetic fixtures stay in the build tree.
- Independent Python recomputation of 22 CSV/JSON report pairs agrees with
  raw/filtered errors, classification, failure gates and work counts. Debug and
  Release aligned/unwelded numerical CSVs are byte-identical. All 576 aligned
  octahedron distances also agree with an analytic
  signed-octant/L1-ball distance calculation. Both compared fields have MAE
  `2.4173e-17`, max `2.2204e-16`, 100% classification, 148 patches/retried queries
  respectively, zero exclusions and zero direct fallbacks.
- Unwelded saved set: 240 queries, zero exclusions; brute-force FP32 MAE/max
  `2.6536e-8`/`7.5819e-8`, retry `2.1575e-8`/`1.7881e-7`, 100% classification.
  Retry uses two extra rays, no direct fallback. All expected reference checks
  pass. Dataset geometry and its 57,600 boundary records remain unchanged.
- Other Release runs with validation pass: typical saved set 240/0 exclusions,
  octahedron saved set 1,000/0, small-hole 32 x 18 576/5, and shrunken-soup-0.7
  32 x 18 576/2. Both filtered methods have 100% classification in each run;
  full error values are in EVALUATION.md. All numerical masks and CSV rows are
  retained. Output/logs are under ignored `results/checkpoint13/` and
  `build/msvc/tests/evaluation*/{Debug,Release}/`.
- Surface-distance SPIR-V validates for Vulkan 1.3 with Shader/Float64
  capabilities. The new command requires FP64; ordinary FP32 winding modes
  retain their existing support. No testcase files were modified and no app
  remains running. Source changes do not alter the three existing winding
  algorithms, their CSV schemas, or the live renderer.

## Retained checkpoint 12 verification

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
finite value. The shared distance exclusion and numerical gates now exist in
`--evaluate`; ordinary reference/heatmap commands remain raw diagnostics.
Final experiment coverage is still pending. No 1080p/16.6 ms, warm speedup or
256 MiB overhead target is certified.
Per-tile submissions/fence waits still prioritize correctness and cancellation.

Checkpoint 15 is next: optimize reuse/submissions and measure separate winding,
display, whole update and memory costs before assessing the full-resolution
target. The user observed slow slider updates; many small submissions/fence
waits, per-job brute-force setup and Debug validation still add overhead. The
comparison viewer has additional display geometry/AS storage to account for.
Checkpoint 16 remains the final three-family experiments and report.

Checkpoint 16 (2026-12-08): the user asked to do checkpoint 16. The review
concerns below were addressed by new reference files only (no mesh changed);
see the status section of `testcases/REVIEW_NOTES.md`. `--evaluate` accepts
`--methods`. The runner `tools/checkpoint16/run_experiments.ps1` and
`tools/checkpoint16/make_report.py` are ready, and `docs/REPORT.md` is the draft.
Remaining: one RTX run of the runner (after generating the scaling meshes),
then copy its `results.md` tables/figures into REPORT.md section 6. Also fill in
PERFORMANCE.md's results from the checkpoint 15 run. Commit titles still need
the user's approval.

Before checkpoint 16: do not regenerate or edit testcases. The user deferred the concerns in
`testcases/REVIEW_NOTES.md`: saved CSVs are not the deliberately aligned stress
set, unwelding preserves geometry, fractional cases need references, and
resolution variants change physical extents. Revisit suitability after both
compared research implementations exist.
