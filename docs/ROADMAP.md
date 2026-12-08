# Checkpoint roadmap

This records the roadmap discussed with the user on 2026-12-07. Work proceeds
one checkpoint at a time. A future item does not authorize implementing the
whole remaining project. Commit titles require the user's approval.

| Checkpoint | Scope | State |
| --- | --- | --- |
| 1 | Vulkan setup, GPU selection, validation, build presets | Implemented |
| 2 | OBJ/JSON/CSV testcase loading and topology inspection | Implemented |
| 3 | First compute shader, synchronization, readback and guards | Implemented |
| 4 | Resizable window and compute-image presentation | Implemented |
| 5 | Vulkan FP32 brute force and optional FP64 numerical reference | Implemented |
| 6 | Static/paired reference heatmaps and captures | Implemented |
| 7 | Live slice-position slider and cancellation | Implemented |
| 8 | BLAS/TLAS builds and all-hit ray queries | Implemented |
| 9 | Paper-base crossings minus boundary cones, static/live views, diagnostics | Implemented; original robustness absent |
| 10 | Investigate and fix finite cone precision | Implemented; exact ray/vertex singularity remains |
| 11 | Paper's local correction port, common-cone cancellation, bounded GPU fallback and validation | Implemented; original unwelded singular query resolved |
| 12 | Bounded barycentric ray retries, recomputed cones, defined fallback and per-query counters | Implemented; full accuracy/performance evaluation pending |
| 13 | Distance-based surface exclusion and final accuracy/classification evaluation using correction/retry/fallback statistics | Implemented; final experiment coverage remains pending |
| 14 | Final comparison viewer: 3D mesh, translucent slice plane, shared slider, paired method heatmaps and absolute-error display | Implemented; error view is raw absolute method difference |
| 15 | Optimize resource reuse/submissions, measure GPU/CPU/display costs and memory, assess full resolution | Code complete; RTX verification run (`tools/checkpoint15/run_rtx_checks.ps1`) pending |
| 16 | Three testcase experiments, suitability assessment, figures, reproducible commands and final report | Code, references and [report draft](REPORT.md) complete; RTX run (`tools/checkpoint16/run_experiments.ps1`) pending |

The 3D mesh-and-plane view was added after the user showed a mesh with a
translucent cutting plane. It now supports camera rotation/zoom and one shared
slice for the plane and both method heatmaps. The difference view compares the
methods directly; reference-based accuracy remains in `--evaluate`. See the
[viewer instructions](COMPARISON_VIEWER.md).

Checkpoint 10 addresses numerical evaluation of the base formula. It does not
implement the paper's local auxiliary-mesh correction or the proposed ray retry
research variant. Checkpoint 11 supplies the separate robustness baseline port,
and checkpoint 12 supplies bounded ray retries. Their FP32/Vulkan adaptations
and remaining limits are explicit. Final comparisons
still require shared effective inputs and separately measured accuracy and
performance. See [current state](PROGRESS.md), [numerical fix](NUMERICAL_STABILITY.md),
[robust port](PAPER_ROBUST.md), [ray retries](RAY_RETRY.md),
[accuracy evaluation](EVALUATION.md), and [project scope](PROJECT.md).
