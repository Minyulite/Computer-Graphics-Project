# Project scope

## Goal

Port the paper's winding-number formulation to Vulkan and visualize the field
on interactive 2D slices through static triangle meshes. The proposal targets
1920 x 1080 queries in at most 16.6 ms of GPU time, with an 8 ms stretch target.
These are targets, not measured results.

Checkpoint 14's [`--viewer`](COMPARISON_VIEWER.md) includes a rotatable 3D mesh
and translucent slice plane linked to the same slider, paired method heatmaps
and a raw absolute-difference display. Reference-based accuracy checks remain
in the separate evaluation command. Performance targets remain unverified.

## Methods

- `brute_force`: sum the signed solid angle of every triangle per query.
- `paper_robust`: ray intersections plus boundary-cone contribution, including
  the paper's local auxiliary-mesh robustness correction.
- `ray_retry`: the same winding-number formulation with a proposed barycentric
  warning check, bounded changes of ray direction, and a brute-force fallback
  when detected suspicious attempts exhaust the retry budget.

All three computational methods are implemented through checkpoint 12. The
retry variant also handles detected singular cones and sends incomplete
traversals/proximity warnings directly to GPU surface summation. See
[the retry policy](RAY_RETRY.md) and [the local-correction port](PAPER_ROBUST.md)
for their explicit implementation choices. Checkpoint 13 supplies the shared
[numerical evaluation harness](EVALUATION.md); final experiment coverage and
performance evaluation remain pending.

Retry directions, thresholds, and retry limits are experimental parameters.
Retries do not guarantee detection of entirely missed intersections. Do not
claim that this variant is more accurate or faster before measuring it.

## Evaluation

All timed comparisons use Vulkan implementations. The proposal's accuracy
targets are mean absolute error <= 1e-4 and inside/outside agreement >= 99.99%,
with a predefined near-surface exclusion distance. The proposal also targets
at most 256 MB of GPU memory overhead excluding the input mesh.

An independent high-precision reference remains necessary. The current plan
is double-precision Vulkan brute force for offline/reference samples, subject
to querying device support. Matching heatmaps alone do not prove correctness.

`--evaluate` now runs the manifest's pair with the same FP32-effective inputs,
a shared Vulkan FP64 point-to-triangle distance mask, and an FP64 brute-force
reference. It exports raw and filtered metrics, work counters and failure status.
The distance mask is fixed before winding evaluation, retains every CSV row,
and excludes distance <= the manifest threshold. Empty eligible sets and invalid
eligible pairs fail. Classification uses strict `w > classification_threshold`.

Record total and per-pass GPU times, numerical errors, classification agreement,
retry/fallback frequencies, preprocessing and acceleration-structure build times,
and memory use. Record GPU/driver details and use consistent benchmark settings.
The second testcase investigates a trade-off against an already robust method.
The third exposes high-boundary limitations rather than promising a speedup.

Checkpoint 15 supplies a separate `--benchmark` mode for warm FP32 methods,
alternating execution order, individual GPU/CPU/wall samples and isolated owned
Vulkan allocation peaks. `--profile` measures window display/update costs.
Numerical gates remain in `--evaluate`. See [performance](PERFORMANCE.md) for
measurement scope and the full-resolution assessment; final testcase suitability
and the report remain checkpoint 16 work.

## Work split

- Testcase work: procedural geometry, shared JSON definitions, known small
  examples, difficult-ray configurations, and boundary-complexity variants.
- Implementation work: Vulkan infrastructure, three algorithms, numerical
  validation, visualization, and measurement.

Both work streams use the contract in `testcases/README.md`.

## Excluded from the baseline scope

Full mesh Boolean systems, full 3D SDF volumes, animated/deforming meshes, and
sparse-point-cloud or Gaussian-splatting work. Volumetric field rendering is
not required for the slice-based demo. Triangle soup is included as a deliberate
stress case, rather than the main real-time workload.
