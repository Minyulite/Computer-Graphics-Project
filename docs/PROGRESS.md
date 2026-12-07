# Project handoff

Updated 2026-12-07. Check Git status and recent commits before resuming; these
notes describe the state at the end of checkpoint 8 development.

- Branch: `feat/coding`.
- Checkpoint 5 commit: `bf5815a`, `feat: add Vulkan brute-force winding numbers`.
- Checkpoint 6 commit: `86b4c98`, `feat: add winding-number heatmap viewer`.
  The user explicitly approved that exact title before the commit was made.
- Checkpoint 7 commit: `e21776e`, `feat: add interactive winding slice slider`.
  The user approved the exact title before it was committed. Future commit
  titles still require the user's approval.
- Checkpoint 8: GPU BLAS/TLAS builds and all-hit compute ray queries are
  implemented and tested. The user approved committing them as
  `feat: add Vulkan acceleration structures and ray queries`; consult Git
  history for the commit hash. Run the new self-check with
  `build/msvc/bin/Release/winding_lab.exe --ray-query-check --validation`.
  `--case PATH` adds raw 8 x 4 slice intersection diagnostics, not winding.
- All 18 enabled CTests passed in the standard Release and separate Debug
  builds. The three primary case diagnostics and SPIR-V validation passed.
  See `docs/RAY_QUERY.md`. The standard Debug viewer was initially running
  and was left alone. After it exited, the standard Debug build was updated
  and its analytic self-check passed with zero validation errors/warnings.
  Normal Debug and Release paths now have checkpoint 8. The separate Debug
  build also has it; that separate folder's Release remains at checkpoint 7.
- The standard Debug executable was running and locked during development.
  The user subsequently stopped it. The regular `build/msvc/bin/Debug`
  executable was then rebuilt, its interactive-case smoke test passed, and
  its shader deployment matched the verified separate build. The separate
  `build/slider-msvc/bin/Debug` and `build/slider-msvc/bin/Release` builds
  remain available; the regular Debug path can now be used again.
  The first failed link had deployed the new shader beside the old binary;
  its checkpoint 6 shader was restored atomically from the committed source
  and hash-verified. The successful rebuild replaced both binary and shader
  with the checkpoint 7 versions using the new 64-byte parameters.
- All 15 enabled CTests passed in both configurations in that separate build.
  Numerical, static-window, interactive input, cancellation, and geometry tests
  reported zero Vulkan validation errors/warnings. See `docs/SLIDER.md`.
- Current live mode: `--heatmap --interactive --case PATH --resolution 64 36`.
  Drag the bottom slider; arrows move; R/Home restores the original plane.
  FP64 remains a separate static/reference operation. No 1080p performance
  target has been established.
- Captures: `results/checkpoint7-initial.png` and
  `results/checkpoint7-slider.png` are lossless PNG encodings of GPU PPM
  captures. The final CSV `results/checkpoint7-slider.csv` was checked against
  the octahedron outside plane at FP32-rounded `z=2.2`.

The research remains Vulkan brute force versus the paper's robust method,
and that robust method versus bounded barycentric ray retries. All timed
winding methods run on Vulkan. FP64 brute force is a validated numerical
reference, not another main research comparison. Same effective FP32-rounded
inputs are promoted for its calculations.

Outstanding algorithm work: the paper's winding formulation and boundary
contribution, the original robustness correction, bounded retries and fallback,
distance-based near-surface exclusion, numerical evaluation, and full-workload
performance measurements. The next checkpoint's scope should be agreed before
starting it; do not infer authorization for the entire remaining project.

Existing testcase concerns in `testcases/REVIEW_NOTES.md` remain deferred by
the user. In particular, the saved edge/vertex CSV samples are not the aligned
ray stress set, unwelding alone preserves triangle geometry, fractional open
references need validation, and resolution variants alter physical extent.
Do not regenerate or change those datasets as part of UI work.
