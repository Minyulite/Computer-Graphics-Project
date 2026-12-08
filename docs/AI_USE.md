# AI-use log

Record substantive AI assistance and the team's verification of it throughout
the project. Team members must be able to explain the code they adopt.

| Date | Tool | Assistance | Review / verification |
| --- | --- | --- | --- |
| 2026-12-06 | Codex | Created repository folders, CMake scaffold, project notes, and an OBJ + JSON testcase contract. No algorithm implementation or generated mesh was added. | Team review pending; scaffold checks are reported in the associated chat. |
| 2026-12-07 | Codex | Implemented checkpoint 1: Vulkan startup, capability-based GPU selection, validation diagnostics, CLI, MSVC CMake presets, setup documentation, and device-selection regression checks. | Corrected the enumeration helper's typed null pointer after the first compile. Debug/Release builds and CTest passed; 11 CLI/startup scenarios passed on the RTX 3050 Ti Laptop GPU, with zero Vulkan validation errors/warnings on successful startup runs. Team source review pending. |
| 2026-12-07 | Codex | Implemented checkpoint 2: JSON/OBJ/CSV input loading, topology and slice diagnostics, `--case` inspection, and input regression/integration checks. Vendored unmodified nlohmann/json v3.12.0 with its MIT license and verified published header hash. | Replaced deprecated C++20 `u8path` usage with explicit UTF-8 path construction. Debug/Release builds and both CTest checks passed; all 24 manifests and 20 available mesh references checked, with four documented missing scaling meshes deferred. Nine input CLI scenarios passed; a Release case run with validation reported zero errors/warnings. Testcase inputs were unchanged. Team source review pending. |
| 2026-12-07 | Codex | Implemented checkpoint 3: GLSL compilation/deployment, owned Vulkan buffers, compute pipeline/descriptor setup, synchronization2 barriers, fence completion, host readback, guard verification, CLI, and opt-in real-GPU tests. | Debug/Release builds and eight-check suites passed on the RTX 3050 Ti. Six GPU sizes covered partial/full groups and 2,073,600 values, with validation enabled. SPIR-V validation and relocation/PATH, bad-file, wrong-arithmetic, missing-guard, argument, and shader-copy checks passed. Host-coherent readback was exercised; the non-coherent invalidation path remains untested on hardware. Team source review pending. |
| 2026-12-07 | Codex | Implemented checkpoint 4: native Windows gradient viewer, optional Vulkan surface/presentation support, RGBA8 compute image, swapchain blit, resize/minimize handling, pixel verification, capture, tests, and documentation. | Synchronization validation caught an acquire/layout-transition dependency; corrected the barrier source stage. Debug/Release nine-check suites and a visible resize/minimize/restore run passed with zero validation errors/warnings. All gradient pixels were checked and an offscreen GPU capture inspected. Desktop screenshot capture was unavailable. Team review and user approval of the commit name are pending. |
| 2026-12-07 | Codex | Implemented checkpoint 5: Vulkan brute-force solid angles, FP32/FP64 shaders, shared FP32 input rounding, compensated tiled accumulation, staging uploads, bounded submissions, timestamp accounting, saved-sample checks, slice CSV export, numerical GPU tests, and documentation. FP64 atan uses half-angle reduction and a series because GLSL supplies only float atan overloads. | Debug/Release builds and ten-check suites passed with zero validation errors/warnings on the RTX 3050 Ti. Analytic fractional/reversed/open/closed/duplicated meshes and random soups matched an independent test-only CPU atan2 oracle. All three primary saved-sample sets passed; a 64 x 36 analytic slice and 32 x 18 open slice were checked. Both SPIR-V modules validated and invalid CLI combinations were rejected. Near-surface distance exclusion, optimized benchmarking, and heatmap presentation remain later work. Non-coherent staging flush remains untested on this hardware. Team source review pending. |
| 2026-12-07 | Codex | Implemented checkpoint 6: computed winding heatmap window, paired FP32/FP64 views, fixed palette, non-finite markers, physical-aspect layout, upward slice-v orientation, labels/bars, shared window renderer, capture, returned numerical results, CLI and documentation. | Debug/Release builds and all twelve enabled CTests passed with zero validation errors/warnings. GPU fixtures checked known colors, clipping, NaN/Inf, orientation, aspect, one/two panels, resize, capture, and one-time preparation. An octahedron precision pair and an open-soup fractional field were visually inspected from losslessly encoded GPU captures. A visible twelve-frame run exercised resize/minimize/restore (four swapchains); CLI rejection checks, headless numerical regression, and SPIR-V validation passed. This displays a completed field; real-time winding recomputation and slice controls remain pending. Team source review pending. |
| 2026-12-07 | Codex | Implemented checkpoint 7: live slice-position slider, mouse/keyboard/reset controls, unit-normal slice translation and projected bounds, cooperative cancellation between Vulkan batches and CPU packing, latest-request publication, fence-safe field updates, final-slice CSV, interactive tests, and handoff/run documentation. | Debug/Release builds and fifteen-check suites passed in build/slider-msvc with zero validation errors/warnings. The ordinary Debug link was blocked by a running executable, which was preserved. Tests covered known oblique geometry, post-dispatch cancellation and queue reuse, stale-result rejection, input/reset, resize/capture, and close while evaluating. A visible run displayed two fields and cancelled one request; 2,304 exported points matched the outside plane at FP32-rounded z=2.2. Captures were inspected. Live preview still uses brute-force jobs; the full-resolution target, acceleration, and final benchmarking remain pending. Team source review pending. |
| 2026-12-07 | Codex | Implemented checkpoint 8: device-address buffers, owned synchronous submissions/timestamps, immutable GPU BLAS/TLAS builds, aligned scratch, all-hit compute ray-query shader, counters/facing/barycentrics, bounded candidate diagnostics, readback guards, CLI, tests and walkthrough. | Standard Release and separate Debug builds and all eighteen enabled CTests passed with zero validation errors/warnings on the RTX 3050 Ti. Analytic fixtures and a test-only independent Moller-Trumbore oracle checked all-hit counts, facing, nearest hit/ID, barycentrics, intervals, reuse, partial batches, degenerates, unwelding, and explicit truncation. Three primary case diagnostics completed; SPIR-V validation passed. Case counts remain raw diagnostics, not certified winding values. The paper formula/correction and retry variant are not implemented. Team source review pending. |
| 2026-12-07 | Codex | Implemented checkpoint 9: oriented boundary chains with multiplicity, retained scene geometry, persistent paper-base compute pipeline, signed crossings minus tiled FP32 cone solid angles, explicit invalid/warning flags, shared winding runner, CSV diagnostics, static/reference heatmaps, cached live slider, and documentation. Checked the paper's base formula and cap orientation; original robustness and retries remain pending. | Standard Debug/Release builds and all 23 enabled CTests passed after fixing fixture state reset and capture-directory setup. Independent CPU double atan2 oracles cover analytic and seeded random meshes; truncation/singularity, tiling/guards, cancellation/reuse, static/live integration, exported values and six rejected CLI combinations were verified. SPIR-V validated; successful GPU runs reported zero validation messages. Typical and octahedron saved samples passed, but the large unwelded case failed (one NaN, max finite error about 0.003735), and shrunken-soup slice MAE was about 1.478e-4 with no flags. These unresolved numerical limitations are documented in PAPER_BASE.md; no final accuracy/speedup claim is made and testcase inputs were unchanged. Captures inspected. Team source review pending. |
| 2026-12-07 | Codex | Implemented checkpoint 10: diagnosed FP32 cancellation in the cone denominator and inconsistent reverse-edge rounding; derived and implemented an equivalent rationalized cross/tangent formula, FMA product residuals, and deterministic orientation arithmetic in the common cone shader. Added independent precision regressions, before/after documentation, and the discussed checkpoint roadmap. | Debug/Release builds and all 24 enabled CTests passed with zero validation messages. Thin/scaled/oblique/reversed cases and actual unwelded/open-soup queries match an independent CPU double surface atan2 oracle; the old shader fails the new regression. The 576-point shrunken-soup MAE improved from 1.478e-4 to 7.213e-8; maximum error from 0.003505 to 5.743e-7. All 239 finite unwelded samples now have max error 1.788e-7; one exact singular query still returns NaN and fails the saved-sample gate. Inputs, ray counts, FP64 references, and the 57,600-record workload were unchanged. SPIR-V validated and has no Float64 capability. Confirmed the paper uses double winding evaluation. Testcase files unchanged; original robustness/retries and final performance remain pending. Team source review pending. |

Checkpoint 11 (2026-12-07, Codex): implemented the FP32 Vulkan local auxiliary
correction in `src/algorithms/paper_robust/` and `shaders/paper_robust/`, indexed
incidence metadata in `src/mesh/robust_topology.*`, bounded result/scratch
buffers, direct GPU fallback, phase timings, CLI/CSV and persistent live/static
ROBUST views. The mathematical method was checked against Sections 4/5 of the
paper. Common cone chains are cancelled before evaluating singular angles.
The Vulkan-specific guard segment handles detected proximity when t=0 is
omitted; patch/candidate budgets and fallback are explicit port choices.
The first compile's reserved GLSL `patch` field was renamed. A surface fixture
exposed t=0 omission and motivated the guard; surface-distance filtering is
still pending, and completely omitted hits are not universally certified.

Verification: Debug/Release builds and all 30 enabled CTests passed with zero
validation errors/warnings. New CPU incidence checks and independent test-only
CPU double surface atan2 oracles cover open/closed vertex/edge correction,
non-manifold/repeated orientation, common-chain cancellation, explicit overflow,
direct fallback, detected invalid surface values, guards, partial batches and
cancellation/reuse. All three primary saved sets passed. The original NaN now
returns 1 using six faces without a full-mesh fallback; all 240 unwelded samples
are finite, with raw MAE about 2.158e-8 and max error 1.788e-7. The aligned slice
uses 148 local patches and all 576 analytic queries pass. Open slice references,
paired/live CSVs, six rejected CLI combinations, captures and Vulkan 1.3 SPIR-V
were verified; the shader has no Float64 capability. Effective inputs, initial
ray counts and references remain unchanged for the unwelded set. Datasets were
not modified. GPU port limits and reproducible commands are in PAPER_ROBUST.md;
final accuracy/performance claims and team source review remain pending.

Checkpoint 12 (2026-12-07, Codex): implemented bounded deterministic ray retries
in `src/algorithms/ray_retry/` and `shaders/ray_retry/`, with a fresh closing cone
for each attempt, per-query history/counters, explicit exhaustion and direct
Vulkan fallback. Added manifest/default schedules, headless CSV, cached RETRY
static/reference views and the live slider. Extracted the existing proximity
guard and surface-angle wrapper into shared shader helpers so the robustness
baseline and extension use the same arithmetic and guard. Added GPU regressions
and updated run instructions, limitations and handoff notes. Checked Vulkan's
ray-traversal watertightness language; retries cannot certify omitted hits.

Verification: standard Debug/Release builds and all 35 enabled CTests passed
with zero validation errors/warnings. Independent test-only CPU double surface
atan2 and analytic fixtures cover changed retry crossings/cones, signed
non-manifold geometry, primary acceptance, zero/eight retry budgets, repeated
bad directions, prefix selection, candidate/proximity fallback, invalid surface
queries, guards, partial batches and cancellation/reuse. The open-square test
requires a changed cone to recover w=1/6. All 240 unwelded samples pass; the
original NaN returns 1 after one retry without direct fallback. An aligned
octahedron slice uses 148 extra rays and passes all 576 analytic queries without
fallback. Raw unwelded MAE/max versus Vulkan FP64 are 2.158e-8/1.788e-7.
Saved typical/octahedron sets and small-hole/shrunken-soup slices also pass.
Retry/robust/heatmap SPIR-V validated for Vulkan 1.3; retry has no Float64
capability. Six invalid CLI combinations were rejected, paired/slider exports
were checked in both configurations, and losslessly encoded captures were
inspected. Testcases were unchanged. Final distance exclusion, fair timing,
memory accounting and team source review remain pending; no speedup is claimed.

Checkpoint 13 (2026-12-08, Codex): implemented a shared Vulkan FP64 exhaustive
point-to-triangle distance mask on effective FP32 inputs, including triangle
interiors, segments and degenerate points. Added `src/evaluation/` with common
raw/filtered error and classification metrics, explicit invalid/empty failures,
patch/retry/fallback aggregation, manifest-pair execution, saved-reference checks
and retained-row CSV/JSON exports. Added headless `--evaluate`, failure exit
codes, source/run documentation and handoff updates. The existing winding
algorithms and live renderer are unchanged. The mask is computed before winding
and cannot depend on method success or barycentric flags.

Verification: standard Debug/Release builds and all 41 enabled CTests passed
with zero validation errors/warnings in successful GPU checks. Six new tests
cover analytic distances and cutoff neighbors, orientation, degenerate/scaled
geometry, tiling/guards/cancellation, invalid/empty metric denominators, strict
classification and inclusive targets, distinct work counters, actual method
surface masks, raw retained NaNs, saved-reference failures, JSON nulls, failure
exports/exit codes and eight invalid CLI combinations. Independent Python
checks recomputed 22 CSV/JSON pairs and analytic octahedron distances; Debug and
Release aligned/unwelded numerical CSVs are byte-identical. The three primary
saved sets, aligned slice, small-hole and shrunken-soup slices pass their filtered
checks. The latter two exclude 5/576 and 2/576 points, respectively. Distance
SPIR-V validates for Vulkan 1.3 with Shader/Float64 capabilities. Testcases remain
unchanged. Numerical distance rounding, broader experiment coverage, warm
performance/memory measurement and team source review remain explicit limits.

Checkpoint 14 (2026-12-08, Codex): implemented `--viewer` with a linked 3D mesh,
translucent finite slice plane, manifest method pair and absolute-difference
panel. Added display-only effective-input normalization, Vulkan closest-hit
surface shading with a static display BLAS/TLAS, original bitmap font/legends,
fixed error scale, orbit/wheel/camera reset and frame-safe view uploads. Reused
the window/swapchain and cancellation loop, separating camera and winding
revisions. Both fields and plane publish one completed offset atomically;
final CSV retains numerical values, raw differences and per-method flags.
Updated CLI/build integration, instructions and handoff. Winding kernels and
testcase inputs are unchanged. Formal FP64/distance accuracy stays in --evaluate.

Verification: standard Debug/Release builds and all 46 enabled CTests passed
with zero validation errors/warnings in successful GPU checks. Five new tests
cover normalized geometry, linked offsets, camera basis/limits, physical layout,
15 rejected CLI combinations, GPU winding/difference colors and orientation,
invalid markers, actual mesh/plane pixels, orbit/zoom/reset without invalidating
work, resize, stale cancellation and latest-slice publication. Analytic initial
and final octahedron exports each contain 576 correct pairs; final effective
z=2.2 gives zero winding. Typical 2,304-query and small-hole/shrunken-soup
576-query fields match evaluation exports exactly. Losslessly converted GPU
captures were inspected, including nonzero/invalid difference fixtures and
fragmented geometry. Comparison SPIR-V validates for Vulkan 1.3 with no Float64
capability. A palette-fixture red channel and a potential label index beyond
its text were corrected before verification. Performance/memory optimization
and team source review remain pending; no real-time target is certified.

Viewer comparison follow-up (2026-12-08, Codex): added viewer-only `--methods A B`
in response to the request to compare uncorrected/corrected methods. Added the
BASE method ID/legend, cached PaperEvaluator, base flags and selected pair names
in logs/CSV, keeping manifests and formal evaluation unchanged. The uncorrected
method still uses the current stable FP32 arithmetic; no winding kernel changed.
Debug/Release builds and all six affected comparison tests pass with zero Vulkan
validation errors/warnings. A build-tree open-octant fixture verifies BASE NaN
versus corrected 1/8 for ROBUST/RETRY and reversed order, retained invalid
differences/flags, and unchanged input. CLI tests reject 20 invalid combinations.
The actual 2,304-query octahedron pair matches analytically and between methods;
six singular-query CSV exports were independently checked and a losslessly
encoded GPU capture inspected. Comparison SPIR-V validates for Vulkan 1.3.
Repository testcases remain untouched. The user approved committing the
follow-up as `feat: allow uncorrected winding comparisons`; team source review
remains pending.

Checkpoint 15 continuation (2026-12-08, Claude Code): continued from pushed
commit `6149e9d` after the previous session ran out of tokens. Built the
previously unbuilt benchmark/profile/metadata code in Debug and Release (no
source fixes were needed; zero compiler warnings) and reviewed Submission,
DispatchBatch, QueryWorkspace, MemoryTracker, Buffer tracking, the brute-force
evaluator and the benchmark runner. Added GPU tests for the new default brute-force
tiling (tests/brute_force_gpu_tests.cpp) and DispatchBatch phase/timestamp
bookkeeping (tests/resource_reuse_gpu_tests.cpp), and the verification script
tools/checkpoint15/ (run_rtx_checks.ps1, compare_csv.py, summarize.py). The
helpers were checked on synthetic CSV/JSON data and the script was dry-run with
its GPU steps skipped; a UTF-8 BOM bug found by that dry run was fixed. The
machine has no ray-query GPU, so the new GPU tests, all other GPU tests and every
measurement remain unexecuted until the RTX run. No winding kernel, shader or
testcase changed.

Checkpoint 16 (2026-12-08, Claude Code): addressed the three testcase review
items without changing a mesh. tools/generate_testcases/references.py writes the
case-02 aligned-slice variant, with analytic values asserted equal to FP64 brute
force (max difference 2.2e-16). It also writes FP64 fractional references for
small-hole and soup-shrink-0.7/0.9: a 64 x 36 slice grid, dropping points within
the exclusion distance with a vectorized point-triangle distance. The manifests'
`expected_samples` now point to them. `--methods` now works with `--evaluate`
(src/app/main.cpp; paper_base rejected), with a CLI rejection test.
tools/checkpoint16/run_experiments.ps1 runs accuracy, the fixed-extent resolution
ablation and the variant sweeps. make_report.py builds the tables and figures.
docs/REPORT.md is the report draft. A first output-format bug was fixed: CSV
coordinates were written with 9 significant digits, now 17 (exact float32). The
loader accepted the new files (sample counts checked). The CLI test passed in
Debug, and the report generator was checked on synthetic results. This machine
has no ray-query GPU, so no evaluation or benchmark ran. evaluation_cli fails
here for that reason, as before.

Checkpoint 7 build correction: the first regular Debug build copied the new
heatmap shader before the link failed on the running executable. Its old
runtime shader was restored atomically from checkpoint 6's committed source
and hash-verified. Subsequent builds used the separate slider directory.

For later entries, include affected files, any corrections to AI suggestions,
numerical comparisons, and relevant paper/specification checks.
