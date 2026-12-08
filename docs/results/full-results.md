# Checkpoint 16 results

Commit `831e0f2` on `feat/coding`, started 2026-12-08T17:39:39 (uncommitted changes present).

## Accuracy (FP64 Vulkan reference, distance-filtered)

Targets: MAE <= 1e-4 and classification agreement >= 99.99% over queries farther than the manifest's surface-exclusion distance. Work fractions are over eligible queries. The last column checks the FP64 reference against the saved expected values.

| case | queries | method | eligible | MAE | max abs err | class. agree | patch | retried | fallback | target | ref vs saved (max) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 01-typical | samples | brute_force | 240/240 | 2.65e-08 | 7.58e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 01-typical | samples | paper_robust | 240/240 | 3.81e-17 | 2.22e-16 | 100.00% | 0.83% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 01-typical | slice64x36 | brute_force | 2263/2304 | 1.95e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical | slice64x36 | paper_robust | 2263/2304 | 3.48e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical | samples | ray_retry | 240/240 | 3.81e-17 | 2.22e-16 | 100.00% | 0.00% | 0.83% | 0.00% | pass | 2.2e-16 (ok) |
| 01-typical | slice64x36 | ray_retry | 2263/2304 | 3.48e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-100k | samples | brute_force | 240/240 | 4.11e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.3e-16 (ok) |
| 01-typical/scale-100k | samples | paper_robust | 240/240 | 7.92e-17 | 2.32e-16 | 100.00% | 0.83% | 0.00% | 0.00% | pass | 2.3e-16 (ok) |
| 01-typical/scale-100k | slice64x36 | brute_force | 2266/2304 | 3.55e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-100k | slice64x36 | paper_robust | 2266/2304 | 6.49e-17 | 2.77e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-100k | samples | ray_retry | 240/240 | 7.92e-17 | 2.32e-16 | 100.00% | 0.00% | 0.83% | 0.00% | pass | 2.3e-16 (ok) |
| 01-typical/scale-100k | slice64x36 | ray_retry | 2266/2304 | 6.49e-17 | 2.77e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-1m | samples | brute_force | 240/240 | 1.13e-07 | 6.17e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 9.5e-16 (ok) |
| 01-typical/scale-1m | samples | paper_robust | 240/240 | 2.25e-16 | 9.51e-16 | 100.00% | 0.83% | 0.00% | 0.00% | pass | 9.5e-16 (ok) |
| 01-typical/scale-1m | slice64x36 | brute_force | 2265/2304 | 9.85e-08 | 5.36e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-1m | slice64x36 | paper_robust | 2265/2304 | 1.81e-16 | 8.88e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-1m | samples | ray_retry | 240/240 | 2.25e-16 | 9.51e-16 | 100.00% | 0.00% | 0.83% | 0.00% | pass | 9.5e-16 (ok) |
| 01-typical/scale-100k | slice16x9 | brute_force | 144/144 | 3.51e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-100k | slice16x9 | paper_robust | 144/144 | 7.38e-17 | 2.31e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-100k | slice16x9 | ray_retry | 144/144 | 7.38e-17 | 2.31e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-1m | slice16x9 | brute_force | 144/144 | 9.05e-08 | 2.97e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-1m | slice16x9 | paper_robust | 144/144 | 1.73e-16 | 6.66e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/scale-1m | slice16x9 | ray_retry | 144/144 | 1.73e-16 | 6.66e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/small-hole | samples | brute_force | 2263/2263 | 2.60e-08 | 1.97e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 3.3e-16 (ok) |
| 01-typical/small-hole | samples | paper_robust | 2263/2263 | 7.70e-09 | 1.13e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 3.3e-16 (ok) |
| 01-typical/small-hole | slice64x36 | brute_force | 2263/2304 | 2.60e-08 | 1.97e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/small-hole | slice64x36 | paper_robust | 2263/2304 | 7.70e-09 | 1.13e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 01-typical/small-hole | samples | ray_retry | 2263/2263 | 7.70e-09 | 1.13e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 3.3e-16 (ok) |
| 01-typical/small-hole | slice64x36 | ray_retry | 2263/2304 | 7.70e-09 | 1.13e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex | samples | paper_robust | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex | samples | ray_retry | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex | slice64x36 | paper_robust | 2304/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 28.12% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex | slice64x36 | ray_retry | 2304/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 0.00% | 28.12% | 0.00% | pass | - |
| 02-edge-vertex | samples | brute_force | 1000/1000 | 1.38e-08 | 6.88e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex | slice64x36 | brute_force | 2304/2304 | 1.41e-08 | 6.33e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/aligned-slice-64x36 | samples | paper_robust | 2304/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 28.12% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/aligned-slice-64x36 | samples | ray_retry | 2304/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 0.00% | 28.12% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/aligned-slice-64x36 | slice64x36 | paper_robust | 2304/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 28.12% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/aligned-slice-64x36 | slice64x36 | ray_retry | 2304/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 0.00% | 28.12% | 0.00% | pass | - |
| 02-edge-vertex/aligned-slice-64x36 | samples | brute_force | 2304/2304 | 1.41e-08 | 6.33e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/aligned-slice-64x36 | slice64x36 | brute_force | 2304/2304 | 1.41e-08 | 6.33e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-03 | samples | paper_robust | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-03 | samples | ray_retry | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-03 | slice64x36 | paper_robust | 2304/2304 | 2.33e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-03 | slice64x36 | ray_retry | 2304/2304 | 2.33e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-03 | samples | brute_force | 1000/1000 | 1.38e-08 | 6.88e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-03 | slice64x36 | brute_force | 2304/2304 | 1.39e-08 | 5.96e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-04 | samples | paper_robust | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-04 | samples | ray_retry | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-04 | slice64x36 | paper_robust | 2304/2304 | 2.38e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-04 | slice64x36 | ray_retry | 2304/2304 | 2.38e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-04 | samples | brute_force | 1000/1000 | 1.38e-08 | 6.88e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-04 | slice64x36 | brute_force | 2304/2304 | 1.38e-08 | 5.96e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-05 | samples | paper_robust | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-05 | samples | ray_retry | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-05 | slice64x36 | paper_robust | 2304/2304 | 2.43e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-05 | slice64x36 | ray_retry | 2304/2304 | 2.43e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-05 | samples | brute_force | 1000/1000 | 1.38e-08 | 6.88e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-05 | slice64x36 | brute_force | 2304/2304 | 1.39e-08 | 5.96e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-06 | samples | paper_robust | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-06 | samples | ray_retry | 1000/1000 | 2.39e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-06 | slice64x36 | paper_robust | 2304/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-06 | slice64x36 | ray_retry | 2304/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/offset-1e-06 | samples | brute_force | 1000/1000 | 1.38e-08 | 6.88e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 02-edge-vertex/offset-1e-06 | slice64x36 | brute_force | 2304/2304 | 1.40e-08 | 7.35e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/scale-131k | samples | paper_robust | 1000/1000 | 9.20e-17 | 4.02e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 4.0e-16 (ok) |
| 02-edge-vertex/scale-131k | samples | ray_retry | 1000/1000 | 9.20e-17 | 4.02e-16 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 4.0e-16 (ok) |
| 02-edge-vertex/scale-131k | slice16x9 | paper_robust | 144/144 | 9.11e-17 | 3.18e-16 | 100.00% | 30.56% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/scale-131k | slice16x9 | ray_retry | 144/144 | 9.11e-17 | 3.18e-16 | 100.00% | 0.00% | 30.56% | 0.00% | pass | - |
| 02-edge-vertex/scale-131k | samples | brute_force | 1000/1000 | 4.86e-08 | 2.60e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 4.0e-16 (ok) |
| 02-edge-vertex/scale-131k | slice16x9 | brute_force | 144/144 | 4.42e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/scale-2m | samples | paper_robust | 1000/1000 | 3.56e-16 | 1.48e-15 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 1.5e-15 (ok) |
| 02-edge-vertex/scale-2m | samples | ray_retry | 1000/1000 | 3.56e-16 | 1.48e-15 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 1.5e-15 (ok) |
| 02-edge-vertex/scale-2m | slice16x9 | paper_robust | 144/144 | 3.35e-16 | 1.34e-15 | 100.00% | 30.56% | 0.00% | 0.00% | pass | - |
| 02-edge-vertex/scale-2m | slice16x9 | ray_retry | 144/144 | 3.35e-16 | 1.34e-15 | 100.00% | 0.00% | 30.56% | 0.00% | pass | - |
| 02-edge-vertex/scale-2m | samples | brute_force | 1000/1000 | 2.09e-07 | 9.01e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 1.5e-15 (ok) |
| 02-edge-vertex/scale-2m | slice16x9 | brute_force | 144/144 | 1.72e-07 | 7.50e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary | samples | brute_force | 240/240 | 2.65e-08 | 7.58e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary | samples | ray_retry | 240/240 | 2.16e-08 | 1.79e-07 | 100.00% | 0.00% | 0.83% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary | slice64x36 | brute_force | 2263/2304 | 1.95e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary | slice64x36 | ray_retry | 2263/2304 | 2.92e-08 | 2.38e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary | samples | paper_robust | 240/240 | 2.16e-08 | 1.79e-07 | 100.00% | 0.83% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary | slice64x36 | paper_robust | 2263/2304 | 2.92e-08 | 2.38e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/soup-shrink-0.7 | samples | brute_force | 2277/2277 | 1.90e-08 | 1.08e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/soup-shrink-0.7 | samples | ray_retry | 2277/2277 | 6.79e-08 | 5.58e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/soup-shrink-0.7 | slice64x36 | brute_force | 2277/2304 | 1.90e-08 | 1.08e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/soup-shrink-0.7 | slice64x36 | ray_retry | 2277/2304 | 6.79e-08 | 5.58e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/soup-shrink-0.7 | samples | paper_robust | 2277/2277 | 6.79e-08 | 5.58e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/soup-shrink-0.7 | slice64x36 | paper_robust | 2277/2304 | 6.79e-08 | 5.58e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/soup-shrink-0.9 | samples | brute_force | 2263/2263 | 2.45e-08 | 1.43e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 3.3e-16 (ok) |
| 03-high-boundary/soup-shrink-0.9 | samples | ray_retry | 2263/2263 | 7.89e-08 | 6.38e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 3.3e-16 (ok) |
| 03-high-boundary/soup-shrink-0.9 | slice64x36 | brute_force | 2263/2304 | 2.45e-08 | 1.43e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/soup-shrink-0.9 | slice64x36 | ray_retry | 2263/2304 | 7.89e-08 | 6.38e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/soup-shrink-0.9 | samples | paper_robust | 2263/2263 | 7.89e-08 | 6.38e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 3.3e-16 (ok) |
| 03-high-boundary/soup-shrink-0.9 | slice64x36 | paper_robust | 2263/2304 | 7.89e-08 | 6.38e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r0.001 | samples | brute_force | 240/240 | 2.65e-08 | 7.58e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r0.001 | samples | ray_retry | 240/240 | 4.70e-11 | 1.19e-09 | 100.00% | 0.00% | 0.83% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r0.001 | slice64x36 | brute_force | 2263/2304 | 1.95e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r0.001 | slice64x36 | ray_retry | 2263/2304 | 1.05e-10 | 2.52e-09 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r0.001 | samples | paper_robust | 240/240 | 4.70e-11 | 1.19e-09 | 100.00% | 0.83% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r0.001 | slice64x36 | paper_robust | 2263/2304 | 1.05e-10 | 2.52e-09 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r0.01 | samples | brute_force | 240/240 | 2.65e-08 | 7.58e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r0.01 | samples | ray_retry | 240/240 | 2.91e-10 | 5.93e-09 | 100.00% | 0.00% | 0.83% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r0.01 | slice64x36 | brute_force | 2263/2304 | 1.95e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r0.01 | slice64x36 | ray_retry | 2263/2304 | 7.84e-10 | 5.96e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r0.01 | samples | paper_robust | 240/240 | 2.91e-10 | 5.93e-09 | 100.00% | 0.83% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r0.01 | slice64x36 | paper_robust | 2263/2304 | 7.84e-10 | 5.96e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r0.1 | samples | brute_force | 240/240 | 2.65e-08 | 7.58e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r0.1 | samples | ray_retry | 240/240 | 1.24e-09 | 5.96e-08 | 100.00% | 0.00% | 0.83% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r0.1 | slice64x36 | brute_force | 2263/2304 | 1.95e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r0.1 | slice64x36 | ray_retry | 2263/2304 | 3.16e-09 | 7.11e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r0.1 | samples | paper_robust | 240/240 | 1.24e-09 | 5.96e-08 | 100.00% | 0.83% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r0.1 | slice64x36 | paper_robust | 2263/2304 | 3.16e-09 | 7.11e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r1.0 | samples | brute_force | 240/240 | 2.65e-08 | 7.58e-08 | 100.00% | 0.00% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r1.0 | samples | ray_retry | 240/240 | 1.03e-08 | 1.19e-07 | 100.00% | 0.00% | 0.83% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r1.0 | slice64x36 | brute_force | 2263/2304 | 1.95e-08 | 1.79e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r1.0 | slice64x36 | ray_retry | 2263/2304 | 1.44e-08 | 1.33e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |
| 03-high-boundary/unweld-r1.0 | samples | paper_robust | 240/240 | 1.08e-08 | 1.19e-07 | 100.00% | 0.83% | 0.00% | 0.00% | pass | 2.2e-16 (ok) |
| 03-high-boundary/unweld-r1.0 | slice64x36 | paper_robust | 2263/2304 | 1.44e-08 | 1.33e-07 | 100.00% | 0.00% | 0.00% | 0.00% | pass | - |

Target missed in 0 of 119 method/query-set rows.

## Resolution ablation at a fixed extent

Base manifests with `--resolution`: the slice keeps its physical extent, so only the sampling density changes (the `res-*` variants also change the extent and are not used here).

| case | resolution | method | excluded | MAE | max abs err | class. agree | patch / retried |
|---|---|---|---|---|---|---|---|
| 01-typical | 64x36 | brute_force | 41/2304 | 1.95e-08 | 1.79e-07 | 100.00% | 0.00% |
| 01-typical | 64x36 | paper_robust | 41/2304 | 3.48e-17 | 2.22e-16 | 100.00% | 0.00% |
| 01-typical | 128x72 | brute_force | 102/9216 | 2.03e-08 | 1.79e-07 | 100.00% | 0.00% |
| 01-typical | 128x72 | paper_robust | 102/9216 | 3.48e-17 | 5.39e-16 | 100.00% | 0.00% |
| 01-typical | 256x144 | brute_force | 468/36864 | 2.03e-08 | 2.98e-07 | 100.00% | 0.00% |
| 01-typical | 256x144 | paper_robust | 468/36864 | 3.40e-17 | 6.66e-16 | 100.00% | 0.00% |
| 02-edge-vertex | 64x36 | paper_robust | 0/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 28.12% |
| 02-edge-vertex | 64x36 | ray_retry | 0/2304 | 2.31e-17 | 2.22e-16 | 100.00% | 28.12% |
| 02-edge-vertex | 128x72 | paper_robust | 17/9216 | 2.50e-17 | 3.33e-16 | 100.00% | 26.80% |
| 02-edge-vertex | 128x72 | ray_retry | 17/9216 | 2.50e-17 | 3.33e-16 | 100.00% | 26.80% |
| 02-edge-vertex | 256x144 | paper_robust | 34/36864 | 2.35e-17 | 4.44e-16 | 100.00% | 26.77% |
| 02-edge-vertex | 256x144 | ray_retry | 34/36864 | 2.35e-17 | 4.44e-16 | 100.00% | 26.77% |
| 03-high-boundary | 64x36 | brute_force | 41/2304 | 1.95e-08 | 1.79e-07 | 100.00% | 0.00% |
| 03-high-boundary | 64x36 | ray_retry | 41/2304 | 2.92e-08 | 2.38e-07 | 100.00% | 0.00% |
| 03-high-boundary | 128x72 | brute_force | 102/9216 | 2.03e-08 | 1.79e-07 | 100.00% | 0.00% |
| 03-high-boundary | 128x72 | ray_retry | 102/9216 | 2.99e-08 | 2.94e-07 | 100.00% | 0.00% |
| 03-high-boundary | 256x144 | brute_force | 468/36864 | 2.03e-08 | 2.98e-07 | 100.00% | 0.00% |
| 03-high-boundary | 256x144 | ray_retry | 468/36864 | 3.04e-08 | 3.60e-07 | 100.00% | 0.00% |

## Performance (Release, validation off)

GPU: NVIDIA GeForce RTX 3050 Ti Laptop GPU. Times are GPU timestamp compute milliseconds per full evaluation (mean over measured runs, order alternated); memory is the device-local overhead excluding original mesh storage. Warmup count is explicit; zero means a cold allocation sample. The tracker excludes driver-private allocations and swapchains. The memory target is 256,000,000 bytes.

| case | resolution | method | GPU mean ms | median | p95 | Mqueries/s | speedup vs BF | setup ms | dispatches | overhead MB | warmups | runs | raw invalid | repeat identical | fingerprint |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 01-typical | 128x72 | brute_force | 40.48 | 40.47 | 40.50 | 0.23 | 1.00 | 34.4 | 750 | 0.22 | 1 | 5 | 0 | yes | 9faa194ceb5af325 |
| 01-typical | 128x72 | paper_base | 0.02 | 0.02 | 0.02 | 380.55 | 1671.32 | 66.5 | 3 | 1.53 | 1 | 5 | 0 | yes | b4cb6a6deb5af325 |
| 01-typical | 1920x1080 | brute_force | 8200.96 | 8200.96 | 8201.14 | 0.25 | 1.00 | 34.9 | 151950 | 49.77 | 1 | 5 | 0 | yes | 053db95c2d10f325 |
| 01-typical | 1920x1080 | paper_base | 4.25 | 4.25 | 4.26 | 487.93 | 1929.73 | 67.9 | 594 | 100.62 | 1 | 5 | 0 | yes | 72bea3796d10f325 |
| 01-typical | 256x144 | brute_force | 147.69 | 148.02 | 148.41 | 0.25 | 1.00 | 37.4 | 2700 | 0.88 | 1 | 5 | 0 | yes | 74b943a77f056325 |
| 01-typical | 256x144 | paper_base | 0.08 | 0.08 | 0.08 | 448.74 | 1797.79 | 67.8 | 11 | 2.85 | 1 | 5 | 0 | yes | 0fa134315f056325 |
| 01-typical | 480x270 | brute_force | 520.45 | 520.30 | 521.07 | 0.25 | 1.00 | 37.9 | 9600 | 3.11 | 1 | 5 | 0 | yes | 4cb4052c9b839025 |
| 01-typical | 480x270 | paper_base | 0.28 | 0.28 | 0.28 | 465.31 | 1868.62 | 66.9 | 38 | 7.30 | 1 | 5 | 0 | yes | 4c27a3469b839025 |
| 01-typical | 64x36 | brute_force | 16.16 | 16.16 | 16.16 | 0.14 | 1.00 | 36.6 | 300 | 0.06 | 1 | 5 | 0 | yes | bb254380a0f85725 |
| 01-typical | 64x36 | paper_base | 0.01 | 0.01 | 0.01 | 285.49 | 2002.62 | 82.0 | 1 | 1.25 | 1 | 5 | 0 | yes | adb7ec18a0f85725 |
| 01-typical | 960x540 | brute_force | 2057.98 | 2058.01 | 2058.08 | 0.25 | 1.00 | 35.7 | 38100 | 12.44 | 1 | 5 | 0 | yes | 392c3571ef65d725 |
| 01-typical | 960x540 | paper_base | 1.08 | 1.08 | 1.09 | 479.43 | 1903.29 | 67.3 | 149 | 25.97 | 1 | 5 | 0 | yes | 0aff61e6ef65d725 |
| 01-typical | 128x72 | paper_robust | 0.04 | 0.04 | 0.04 | 225.56 | 990.65 | 459.5 | 13 | 5.29 | 1 | 5 | 0 | yes | b4cb6a6deb5af325 |
| 01-typical | 128x72 | ray_retry | 0.03 | 0.03 | 0.03 | 322.51 | 1416.41 | 206.1 | 6 | 2.28 | 1 | 5 | 0 | yes | b4cb6a6deb5af325 |
| 01-typical | 1920x1080 | paper_robust | 9.42 | 8.41 | 11.06 | 220.15 | 870.69 | 454.6 | 2829 | 57.24 | 1 | 5 | 0 | yes | e2ed4fad4d10f325 |
| 01-typical | 1920x1080 | ray_retry | 7.07 | 7.40 | 8.44 | 293.44 | 1160.56 | 209.4 | 1279 | 38.92 | 1 | 5 | 0 | yes | e2ed4fad4d10f325 |
| 01-typical | 256x144 | paper_robust | 1.21 | 1.21 | 1.21 | 30.58 | 122.52 | 481.5 | 125 | 15.02 | 1 | 5 | 0 | yes | 8b6626319f056325 |
| 01-typical | 256x144 | ray_retry | 1.16 | 1.16 | 1.16 | 31.81 | 127.44 | 207.0 | 97 | 4.50 | 1 | 5 | 0 | yes | 8b6626319f056325 |
| 01-typical | 480x270 | paper_robust | 1.53 | 1.53 | 1.54 | 84.73 | 340.26 | 458.5 | 247 | 26.14 | 1 | 5 | 0 | yes | 4c27a3469b839025 |
| 01-typical | 480x270 | ray_retry | 1.37 | 1.37 | 1.39 | 94.29 | 378.66 | 204.5 | 151 | 7.81 | 1 | 5 | 0 | yes | 4c27a3469b839025 |
| 01-typical | 64x36 | paper_robust | 0.02 | 0.02 | 0.02 | 153.06 | 1073.68 | 455.2 | 4 | 2.86 | 1 | 5 | 0 | yes | adb7ec18a0f85725 |
| 01-typical | 64x36 | ray_retry | 0.01 | 0.01 | 0.01 | 188.19 | 1320.08 | 208.7 | 2 | 1.73 | 1 | 5 | 0 | yes | adb7ec18a0f85725 |
| 01-typical | 960x540 | paper_robust | 2.90 | 2.90 | 2.91 | 178.75 | 709.61 | 454.3 | 764 | 32.36 | 1 | 5 | 0 | yes | 9d1875b9ef65d725 |
| 01-typical | 960x540 | ray_retry | 2.27 | 2.27 | 2.27 | 228.72 | 907.98 | 203.5 | 377 | 14.03 | 1 | 5 | 0 | yes | 9d1875b9ef65d725 |
| 01-typical/scale-100k | 64x36 | brute_force | 103.68 | 104.18 | 104.63 | 0.02 | 1.00 | 36.2 | 1564 | 0.06 | 1 | 5 | 0 | yes | bb91059b20f85725 |
| 01-typical/scale-100k | 64x36 | paper_base | 0.02 | 0.02 | 0.02 | 113.49 | 5106.99 | 101.0 | 3 | 6.44 | 1 | 5 | 0 | yes | 1f67ec18a0f85725 |
| 01-typical/scale-100k | 64x36 | paper_robust | 0.02 | 0.02 | 0.02 | 108.17 | 4867.60 | 542.4 | 9 | 11.42 | 1 | 5 | 0 | yes | 1f67ec18a0f85725 |
| 01-typical/scale-100k | 64x36 | ray_retry | 0.02 | 0.02 | 0.02 | 139.37 | 6271.54 | 241.1 | 6 | 8.19 | 1 | 5 | 0 | yes | 1f67ec18a0f85725 |
| 01-typical/scale-1m | 64x36 | brute_force | 1201.02 | 1201.02 | 1201.05 | 0.00 | 1.00 | 48.8 | 15626 | 0.06 | 1 | 5 | 0 | yes | f0b0acf4e0f85725 |
| 01-typical/scale-1m | 64x36 | paper_base | 0.03 | 0.03 | 0.03 | 89.15 | 46473.34 | 621.6 | 3 | 64.34 | 1 | 5 | 0 | yes | adb7ec18a0f85725 |
| 01-typical/scale-1m | 64x36 | paper_robust | 0.02 | 0.02 | 0.03 | 94.54 | 49280.29 | 1051.7 | 9 | 106.78 | 1 | 5 | 0 | yes | adb7ec18a0f85725 |
| 01-typical/scale-1m | 64x36 | ray_retry | 0.02 | 0.02 | 0.02 | 118.42 | 61730.05 | 847.8 | 6 | 80.15 | 1 | 5 | 0 | yes | adb7ec18a0f85725 |
| 01-typical/small-hole | 64x36 | brute_force | 21.28 | 21.28 | 21.28 | 0.11 | 1.00 | 34.1 | 300 | 0.06 | 1 | 5 | 0 | yes | 4b643f8a40f85725 |
| 01-typical/small-hole | 64x36 | paper_base | 0.02 | 0.02 | 0.02 | 122.95 | 1135.70 | 66.9 | 1 | 1.24 | 1 | 5 | 0 | yes | 4f6c5928c0f85725 |
| 01-typical/small-hole | 64x36 | paper_robust | 0.03 | 0.03 | 0.03 | 74.01 | 683.66 | 485.1 | 6 | 2.85 | 1 | 5 | 0 | yes | 7df63eaaa0f85725 |
| 01-typical/small-hole | 64x36 | ray_retry | 0.02 | 0.02 | 0.02 | 98.44 | 909.31 | 216.8 | 3 | 1.72 | 1 | 5 | 0 | yes | 7df63eaaa0f85725 |
| 02-edge-vertex/aligned-slice-64x36 | 64x36 | brute_force | 8.71 | 8.71 | 8.71 | 0.26 | 1.00 | 31.3 | 128 | 0.06 | 1 | 5 | 0 | yes | 9536e01280f85725 |
| 02-edge-vertex/aligned-slice-64x36 | 64x36 | paper_base | 0.01 | 0.01 | 0.01 | 342.21 | 1293.67 | 62.3 | 1 | 0.58 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/aligned-slice-64x36 | 64x36 | paper_robust | 0.42 | 0.42 | 0.42 | 5.44 | 20.57 | 497.1 | 4 | 1.69 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/aligned-slice-64x36 | 64x36 | ray_retry | 0.02 | 0.02 | 0.02 | 95.87 | 362.44 | 207.0 | 4 | 0.85 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex | 128x72 | brute_force | 21.82 | 21.82 | 21.82 | 0.42 | 1.00 | 32.2 | 320 | 0.22 | 1 | 5 | 1 | yes | b106b333ab5af325 |
| 02-edge-vertex | 128x72 | paper_base | 0.02 | 0.02 | 0.02 | 504.38 | 1194.36 | 63.9 | 3 | 0.91 | 1 | 5 | 0 | yes | 1bab6a6deb5af325 |
| 02-edge-vertex | 1920x1080 | brute_force | 3350.24 | 3349.28 | 3354.06 | 0.62 | 1.00 | 31.9 | 64832 | 49.77 | 1 | 5 | 60 | yes | e04d3c420d10f325 |
| 02-edge-vertex | 1920x1080 | paper_base | 2.69 | 2.69 | 2.70 | 769.69 | 1243.56 | 62.6 | 507 | 100.00 | 1 | 5 | 0 | yes | 19fea3796d10f325 |
| 02-edge-vertex | 256x144 | brute_force | 59.71 | 60.09 | 60.11 | 0.62 | 1.00 | 32.5 | 1152 | 0.88 | 1 | 5 | 0 | yes | eb4ea1db7f056325 |
| 02-edge-vertex | 256x144 | paper_base | 0.05 | 0.05 | 0.05 | 758.49 | 1228.63 | 65.7 | 9 | 2.24 | 1 | 5 | 0 | yes | fbb134315f056325 |
| 02-edge-vertex | 480x270 | brute_force | 212.02 | 212.55 | 212.56 | 0.61 | 1.00 | 33.3 | 4096 | 3.11 | 1 | 5 | 0 | yes | 25ac34569b839025 |
| 02-edge-vertex | 480x270 | paper_base | 0.17 | 0.17 | 0.17 | 783.52 | 1281.81 | 63.7 | 32 | 6.69 | 1 | 5 | 0 | yes | f557a3469b839025 |
| 02-edge-vertex | 64x36 | brute_force | 8.72 | 8.72 | 8.72 | 0.26 | 1.00 | 33.5 | 128 | 0.06 | 1 | 5 | 0 | yes | 9536e01280f85725 |
| 02-edge-vertex | 64x36 | paper_base | 0.01 | 0.01 | 0.01 | 346.82 | 1312.51 | 64.7 | 1 | 0.58 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex | 960x540 | brute_force | 840.59 | 840.59 | 840.60 | 0.62 | 1.00 | 31.2 | 16256 | 12.44 | 1 | 5 | 0 | yes | c12a8e45ef65d725 |
| 02-edge-vertex | 960x540 | paper_base | 0.67 | 0.68 | 0.68 | 768.55 | 1246.21 | 63.4 | 127 | 25.35 | 1 | 5 | 0 | yes | 186f61e6ef65d725 |
| 02-edge-vertex/offset-1e-03 | 64x36 | brute_force | 8.71 | 8.71 | 8.71 | 0.26 | 1.00 | 32.7 | 128 | 0.06 | 1 | 5 | 0 | yes | 2f3fb99c60f85725 |
| 02-edge-vertex/offset-1e-03 | 64x36 | paper_base | 0.01 | 0.01 | 0.01 | 400.00 | 1512.23 | 64.0 | 1 | 0.58 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-03 | 64x36 | paper_robust | 0.01 | 0.01 | 0.02 | 158.45 | 599.03 | 459.6 | 4 | 1.69 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-03 | 64x36 | ray_retry | 0.01 | 0.01 | 0.01 | 210.77 | 796.84 | 204.2 | 2 | 0.85 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-04 | 64x36 | brute_force | 8.71 | 8.71 | 8.71 | 0.26 | 1.00 | 33.0 | 128 | 0.06 | 1 | 5 | 0 | yes | 1739645b40f85725 |
| 02-edge-vertex/offset-1e-04 | 64x36 | paper_base | 0.01 | 0.01 | 0.01 | 395.17 | 1493.96 | 67.1 | 1 | 0.58 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-04 | 64x36 | paper_robust | 0.01 | 0.01 | 0.02 | 156.25 | 590.71 | 463.1 | 4 | 1.69 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-04 | 64x36 | ray_retry | 0.01 | 0.01 | 0.01 | 214.67 | 811.57 | 201.1 | 2 | 0.85 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-05 | 64x36 | brute_force | 8.71 | 8.71 | 8.71 | 0.26 | 1.00 | 30.5 | 128 | 0.06 | 1 | 5 | 0 | yes | 00e52f64a0f85725 |
| 02-edge-vertex/offset-1e-05 | 64x36 | paper_base | 0.01 | 0.01 | 0.01 | 392.16 | 1482.61 | 62.2 | 1 | 0.58 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-05 | 64x36 | paper_robust | 0.02 | 0.02 | 0.02 | 150.00 | 567.10 | 464.0 | 4 | 1.69 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-05 | 64x36 | ray_retry | 0.01 | 0.01 | 0.01 | 211.27 | 798.73 | 207.7 | 2 | 0.85 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-06 | 64x36 | brute_force | 8.71 | 8.71 | 8.71 | 0.26 | 1.00 | 35.9 | 128 | 0.06 | 1 | 5 | 0 | yes | dce128c6c0f85725 |
| 02-edge-vertex/offset-1e-06 | 64x36 | paper_base | 0.01 | 0.01 | 0.01 | 327.87 | 1239.52 | 63.1 | 1 | 0.58 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-06 | 64x36 | paper_robust | 0.02 | 0.02 | 0.02 | 152.03 | 574.74 | 500.9 | 4 | 1.69 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/offset-1e-06 | 64x36 | ray_retry | 0.01 | 0.01 | 0.01 | 204.55 | 773.29 | 202.2 | 2 | 0.85 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex | 128x72 | paper_robust | 1.08 | 1.08 | 1.09 | 8.51 | 20.15 | 517.3 | 45 | 4.12 | 1 | 5 | 17 | yes | ffc36a6deb5af325 |
| 02-edge-vertex | 128x72 | ray_retry | 0.50 | 0.53 | 0.53 | 18.33 | 43.41 | 300.5 | 44 | 1.40 | 1 | 5 | 17 | yes | ffc36a6deb5af325 |
| 02-edge-vertex | 1920x1080 | paper_robust | 88.42 | 88.97 | 89.37 | 23.45 | 37.89 | 476.9 | 2596 | 56.11 | 1 | 5 | 1020 | yes | 07de1b024d10f325 |
| 02-edge-vertex | 1920x1080 | ray_retry | 5.87 | 5.87 | 5.89 | 352.97 | 570.28 | 202.2 | 1558 | 38.07 | 1 | 5 | 1020 | yes | 07de1b024d10f325 |
| 02-edge-vertex | 256x144 | paper_robust | 2.09 | 2.04 | 2.21 | 17.67 | 28.62 | 478.5 | 78 | 13.85 | 1 | 5 | 34 | yes | 9ab134315f056325 |
| 02-edge-vertex | 256x144 | ray_retry | 0.59 | 0.59 | 0.59 | 62.23 | 100.80 | 201.7 | 68 | 3.61 | 1 | 5 | 34 | yes | 9ab134315f056325 |
| 02-edge-vertex | 480x270 | paper_robust | 7.63 | 7.60 | 7.78 | 16.99 | 27.80 | 504.3 | 192 | 24.97 | 1 | 5 | 128 | yes | 21e7a3469b839025 |
| 02-edge-vertex | 480x270 | ray_retry | 0.86 | 0.86 | 0.87 | 149.92 | 245.27 | 226.3 | 160 | 6.94 | 1 | 5 | 128 | yes | 21e7a3469b839025 |
| 02-edge-vertex | 64x36 | paper_robust | 0.32 | 0.32 | 0.32 | 7.18 | 27.19 | 544.4 | 4 | 1.69 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex | 64x36 | ray_retry | 0.02 | 0.02 | 0.02 | 127.16 | 481.24 | 237.9 | 4 | 0.85 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex | 960x540 | paper_robust | 24.24 | 24.21 | 24.44 | 21.39 | 34.68 | 489.3 | 673 | 31.20 | 1 | 5 | 256 | yes | a97f61e6ef65d725 |
| 02-edge-vertex | 960x540 | ray_retry | 1.91 | 1.91 | 1.91 | 271.81 | 440.74 | 205.4 | 414 | 13.16 | 1 | 5 | 256 | yes | a97f61e6ef65d725 |
| 02-edge-vertex/scale-131k | 64x36 | brute_force | 140.71 | 140.69 | 140.78 | 0.02 | 1.00 | 34.9 | 2048 | 0.06 | 1 | 5 | 0 | yes | 77c02954a0f85725 |
| 02-edge-vertex/scale-131k | 64x36 | paper_base | 0.02 | 0.02 | 0.02 | 147.24 | 8992.04 | 106.9 | 3 | 8.44 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/scale-131k | 64x36 | paper_robust | 0.42 | 0.42 | 0.43 | 5.43 | 331.43 | 506.0 | 9 | 14.71 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/scale-131k | 64x36 | ray_retry | 0.03 | 0.03 | 0.03 | 79.98 | 4884.59 | 250.0 | 12 | 10.67 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/scale-2m | 64x36 | brute_force | 2266.58 | 2266.58 | 2266.60 | 0.00 | 1.00 | 96.8 | 32768 | 0.06 | 1 | 5 | 0 | yes | 7d4f461c60f85725 |
| 02-edge-vertex/scale-2m | 64x36 | paper_base | 0.02 | 0.02 | 0.02 | 118.50 | 116574.28 | 1231.1 | 3 | 134.92 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/scale-2m | 64x36 | paper_robust | 0.43 | 0.43 | 0.43 | 5.33 | 5245.15 | 1726.8 | 9 | 223.03 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 02-edge-vertex/scale-2m | 64x36 | ray_retry | 0.03 | 0.03 | 0.04 | 66.94 | 65852.11 | 1576.8 | 12 | 167.88 | 1 | 5 | 0 | yes | dfd7ec18a0f85725 |
| 03-high-boundary | 128x72 | brute_force | 47.08 | 48.79 | 49.20 | 0.20 | 1.00 | 34.4 | 750 | 0.22 | 1 | 5 | 0 | yes | 9faa194ceb5af325 |
| 03-high-boundary | 128x72 | paper_base | 103.74 | 103.82 | 103.91 | 0.09 | 0.45 | 75.0 | 2304 | 2.45 | 1 | 5 | 0 | yes | 4f92aceb2b5af325 |
| 03-high-boundary | 1920x1080 | brute_force | 8986.68 | 8986.32 | 8987.53 | 0.23 | 1.00 | 37.8 | 151950 | 49.77 | 1 | 3 | 0 | yes | 053db95c2d10f325 |
| 03-high-boundary | 1920x1080 | paper_base | 19718.49 | 19699.82 | 19780.92 | 0.11 | 0.46 | 85.0 | 456192 | 101.54 | 1 | 3 | 0 | yes | 4f93b6fd8d10f325 |
| 03-high-boundary | 256x144 | brute_force | 163.77 | 163.72 | 164.09 | 0.23 | 1.00 | 37.4 | 2700 | 0.88 | 1 | 5 | 0 | yes | 74b943a77f056325 |
| 03-high-boundary | 256x144 | paper_base | 368.25 | 368.22 | 371.92 | 0.10 | 0.44 | 83.5 | 8448 | 3.77 | 1 | 5 | 0 | yes | 3d8b2d80bf056325 |
| 03-high-boundary | 480x270 | brute_force | 569.45 | 569.59 | 569.68 | 0.23 | 1.00 | 33.2 | 9600 | 3.11 | 1 | 5 | 0 | yes | 4cb4052c9b839025 |
| 03-high-boundary | 480x270 | paper_base | 1263.47 | 1262.29 | 1268.27 | 0.10 | 0.45 | 75.3 | 29184 | 8.23 | 1 | 5 | 0 | yes | 37e2f5b11b839025 |
| 03-high-boundary | 64x36 | brute_force | 20.62 | 22.61 | 22.67 | 0.11 | 1.00 | 33.8 | 300 | 0.06 | 1 | 5 | 0 | yes | bb254380a0f85725 |
| 03-high-boundary | 64x36 | paper_base | 32.65 | 34.14 | 34.15 | 0.07 | 0.63 | 75.5 | 510 | 2.12 | 1 | 5 | 0 | yes | 9822d60960f85725 |
| 03-high-boundary | 960x540 | brute_force | 2255.65 | 2257.82 | 2260.35 | 0.23 | 1.00 | 33.9 | 38100 | 12.44 | 1 | 5 | 0 | yes | 392c3571ef65d725 |
| 03-high-boundary | 960x540 | paper_base | 4948.29 | 4931.55 | 4977.22 | 0.10 | 0.46 | 73.8 | 114432 | 26.89 | 1 | 5 | 0 | yes | 713a5df50f65d725 |
| 03-high-boundary | 128x72 | paper_robust | 63.26 | 63.54 | 63.71 | 0.15 | 0.74 | 518.1 | 4621 | 7.86 | 1 | 5 | 0 | yes | 4f92aceb2b5af325 |
| 03-high-boundary | 128x72 | ray_retry | 54.28 | 54.56 | 54.73 | 0.17 | 0.87 | 219.0 | 2310 | 3.97 | 1 | 5 | 0 | yes | 4f92aceb2b5af325 |
| 03-high-boundary | 1920x1080 | paper_robust | 10853.78 | 10850.32 | 11007.36 | 0.19 | 0.83 | 497.1 | 927501 | 59.82 | 1 | 5 | 0 | yes | 7a8d6a086d10f325 |
| 03-high-boundary | 1920x1080 | ray_retry | 9079.34 | 9092.80 | 9240.49 | 0.23 | 0.99 | 221.0 | 463615 | 40.61 | 1 | 5 | 0 | yes | 7a8d6a086d10f325 |
| 03-high-boundary | 256x144 | paper_robust | 209.32 | 208.36 | 217.22 | 0.18 | 0.78 | 484.2 | 17021 | 17.59 | 1 | 5 | 0 | yes | 936646497f056325 |
| 03-high-boundary | 256x144 | ray_retry | 170.45 | 171.34 | 175.40 | 0.22 | 0.96 | 219.2 | 8545 | 6.18 | 1 | 5 | 0 | yes | 936646497f056325 |
| 03-high-boundary | 480x270 | paper_robust | 675.39 | 675.40 | 681.13 | 0.19 | 0.84 | 489.9 | 58615 | 28.71 | 1 | 5 | 0 | yes | d2b245983b839025 |
| 03-high-boundary | 480x270 | ray_retry | 558.09 | 555.77 | 566.42 | 0.23 | 1.02 | 221.0 | 29335 | 9.50 | 1 | 5 | 0 | yes | d2b245983b839025 |
| 03-high-boundary | 64x36 | paper_robust | 43.08 | 43.07 | 43.11 | 0.05 | 0.48 | 531.4 | 1024 | 5.43 | 1 | 5 | 0 | yes | 9822d60960f85725 |
| 03-high-boundary | 64x36 | ray_retry | 37.12 | 37.93 | 37.96 | 0.06 | 0.56 | 226.3 | 512 | 3.42 | 1 | 5 | 0 | yes | 9822d60960f85725 |
| 03-high-boundary | 960x540 | paper_robust | 2694.10 | 2707.54 | 2728.93 | 0.19 | 0.84 | 481.8 | 232700 | 34.93 | 1 | 5 | 0 | yes | ae1dbe7a4f65d725 |
| 03-high-boundary | 960x540 | ray_retry | 2199.22 | 2199.73 | 2215.05 | 0.24 | 1.03 | 219.4 | 116345 | 15.72 | 1 | 5 | 0 | yes | ae1dbe7a4f65d725 |
| 03-high-boundary/soup-shrink-0.7 | 64x36 | brute_force | 21.65 | 22.51 | 28.33 | 0.11 | 1.00 | 35.2 | 300 | 0.06 | 1 | 5 | 0 | yes | a0d71448a0f85725 |
| 03-high-boundary/soup-shrink-0.7 | 64x36 | paper_base | 35.33 | 34.06 | 42.16 | 0.07 | 0.61 | 75.6 | 510 | 2.12 | 1 | 5 | 0 | yes | f4d02e96a0f85725 |
| 03-high-boundary/soup-shrink-0.7 | 64x36 | paper_robust | 45.05 | 42.95 | 53.66 | 0.05 | 0.48 | 684.8 | 1024 | 5.43 | 1 | 5 | 0 | yes | 50dd6074e0f85725 |
| 03-high-boundary/soup-shrink-0.7 | 64x36 | ray_retry | 38.50 | 37.56 | 43.68 | 0.06 | 0.56 | 288.1 | 512 | 3.42 | 1 | 5 | 0 | yes | 50dd6074e0f85725 |
| 03-high-boundary/soup-shrink-0.9 | 64x36 | brute_force | 20.62 | 22.62 | 22.70 | 0.11 | 1.00 | 38.7 | 300 | 0.06 | 1 | 5 | 0 | yes | f633624dc0f85725 |
| 03-high-boundary/soup-shrink-0.9 | 64x36 | paper_base | 32.69 | 34.23 | 34.24 | 0.07 | 0.63 | 84.5 | 510 | 2.12 | 1 | 5 | 0 | yes | 86c3636da0f85725 |
| 03-high-boundary/soup-shrink-0.9 | 64x36 | paper_robust | 42.96 | 42.96 | 43.00 | 0.05 | 0.48 | 491.1 | 1024 | 5.43 | 1 | 5 | 0 | yes | e498063b80f85725 |
| 03-high-boundary/soup-shrink-0.9 | 64x36 | ray_retry | 36.93 | 37.63 | 37.69 | 0.06 | 0.56 | 221.7 | 512 | 3.42 | 1 | 5 | 0 | yes | e498063b80f85725 |
| 03-high-boundary/unweld-r0.001 | 64x36 | brute_force | 16.16 | 16.16 | 16.16 | 0.14 | 1.00 | 36.9 | 300 | 0.06 | 1 | 5 | 0 | yes | bb254380a0f85725 |
| 03-high-boundary/unweld-r0.001 | 64x36 | paper_base | 0.01 | 0.01 | 0.01 | 161.94 | 1135.94 | 90.8 | 1 | 1.25 | 1 | 5 | 0 | yes | 8675a09ee0f85725 |
| 03-high-boundary/unweld-r0.001 | 64x36 | paper_robust | 0.03 | 0.03 | 0.03 | 74.50 | 522.60 | 482.9 | 6 | 2.86 | 1 | 5 | 0 | yes | 8675a09ee0f85725 |
| 03-high-boundary/unweld-r0.001 | 64x36 | ray_retry | 0.02 | 0.02 | 0.02 | 99.56 | 698.34 | 205.9 | 3 | 1.73 | 1 | 5 | 0 | yes | 8675a09ee0f85725 |
| 03-high-boundary/unweld-r0.01 | 64x36 | brute_force | 21.35 | 21.35 | 21.35 | 0.11 | 1.00 | 34.5 | 300 | 0.06 | 1 | 5 | 0 | yes | bb254380a0f85725 |
| 03-high-boundary/unweld-r0.01 | 64x36 | paper_base | 0.12 | 0.12 | 0.12 | 19.90 | 184.38 | 69.1 | 2 | 1.25 | 1 | 5 | 0 | yes | ba37aded60f85725 |
| 03-high-boundary/unweld-r0.01 | 64x36 | paper_robust | 0.13 | 0.13 | 0.13 | 17.80 | 164.94 | 494.5 | 8 | 2.86 | 1 | 5 | 0 | yes | ba37aded60f85725 |
| 03-high-boundary/unweld-r0.01 | 64x36 | ray_retry | 0.11 | 0.11 | 0.11 | 21.37 | 198.05 | 204.9 | 4 | 1.73 | 1 | 5 | 0 | yes | ba37aded60f85725 |
| 03-high-boundary/unweld-r0.1 | 64x36 | brute_force | 20.01 | 21.40 | 21.41 | 0.12 | 1.00 | 32.9 | 300 | 0.06 | 1 | 5 | 0 | yes | bb254380a0f85725 |
| 03-high-boundary/unweld-r0.1 | 64x36 | paper_base | 1.05 | 1.10 | 1.10 | 2.18 | 18.97 | 67.2 | 17 | 1.25 | 1 | 5 | 0 | yes | 2f6129eb80f85725 |
| 03-high-boundary/unweld-r0.1 | 64x36 | paper_robust | 1.21 | 1.21 | 1.21 | 1.90 | 16.54 | 462.9 | 38 | 2.93 | 1 | 5 | 0 | yes | 2f6129eb80f85725 |
| 03-high-boundary/unweld-r0.1 | 64x36 | ray_retry | 1.02 | 1.02 | 1.02 | 2.25 | 19.56 | 204.5 | 19 | 1.78 | 1 | 5 | 0 | yes | 2f6129eb80f85725 |
| 03-high-boundary/unweld-r1.0 | 64x36 | brute_force | 22.02 | 22.03 | 22.08 | 0.10 | 1.00 | 32.6 | 300 | 0.06 | 1 | 5 | 0 | yes | bb254380a0f85725 |
| 03-high-boundary/unweld-r1.0 | 64x36 | paper_base | 10.92 | 10.93 | 11.01 | 0.21 | 2.02 | 71.5 | 170 | 1.50 | 1 | 5 | 0 | yes | 385149d500f85725 |
| 03-high-boundary/unweld-r1.0 | 64x36 | paper_robust | 12.90 | 13.96 | 14.04 | 0.18 | 1.71 | 478.7 | 344 | 3.60 | 1 | 5 | 0 | yes | 385149d500f85725 |
| 03-high-boundary/unweld-r1.0 | 64x36 | ray_retry | 11.17 | 12.33 | 12.36 | 0.21 | 1.97 | 213.3 | 172 | 2.20 | 1 | 5 | 0 | yes | 385149d500f85725 |

### Resolution ladder (fixed extent)

![GPU time vs query count](figures/resolution_scaling.png)

### Sweep: triangle count (case 01)

![triangle count (case 01)](figures/sweep_01-typical.png)

| case | triangles | method | GPU mean ms | dispatches |
|---|---|---|---|---|
| 01-typical | 19200 | brute_force | 16.16 | 300 |
| 01-typical/scale-100k | 100000 | brute_force | 103.68 | 1564 |
| 01-typical/scale-1m | 1000000 | brute_force | 1201.02 | 15626 |
| 01-typical | 19200 | paper_base | 0.01 | 1 |
| 01-typical/scale-100k | 100000 | paper_base | 0.02 | 3 |
| 01-typical/scale-1m | 1000000 | paper_base | 0.03 | 3 |
| 01-typical | 19200 | paper_robust | 0.02 | 4 |
| 01-typical/scale-100k | 100000 | paper_robust | 0.02 | 9 |
| 01-typical/scale-1m | 1000000 | paper_robust | 0.02 | 9 |
| 01-typical | 19200 | ray_retry | 0.01 | 2 |
| 01-typical/scale-100k | 100000 | ray_retry | 0.02 | 6 |
| 01-typical/scale-1m | 1000000 | ray_retry | 0.02 | 6 |

### Sweep: triangle count (case 02)

![triangle count (case 02)](figures/sweep_02-edge-vertex.png)

| case | triangles | method | GPU mean ms | dispatches |
|---|---|---|---|---|
| 02-edge-vertex | 8192 | brute_force | 8.72 | 128 |
| 02-edge-vertex/scale-131k | 131072 | brute_force | 140.71 | 2048 |
| 02-edge-vertex/scale-2m | 2097152 | brute_force | 2266.58 | 32768 |
| 02-edge-vertex | 8192 | paper_base | 0.01 | 1 |
| 02-edge-vertex/scale-131k | 131072 | paper_base | 0.02 | 3 |
| 02-edge-vertex/scale-2m | 2097152 | paper_base | 0.02 | 3 |
| 02-edge-vertex | 8192 | paper_robust | 0.32 | 4 |
| 02-edge-vertex/scale-131k | 131072 | paper_robust | 0.42 | 9 |
| 02-edge-vertex/scale-2m | 2097152 | paper_robust | 0.43 | 9 |
| 02-edge-vertex | 8192 | ray_retry | 0.02 | 4 |
| 02-edge-vertex/scale-131k | 131072 | ray_retry | 0.03 | 12 |
| 02-edge-vertex/scale-2m | 2097152 | ray_retry | 0.03 | 12 |

### Sweep: boundary edges (case 03)

![boundary edges (case 03)](figures/sweep_03-high-boundary.png)

| case | oriented boundary edges |B| | method | GPU mean ms | dispatches |
|---|---|---|---|---|
| 03-high-boundary/unweld-r0.001 | 18 | brute_force | 16.16 | 300 |
| 03-high-boundary/unweld-r0.01 | 192 | brute_force | 21.35 | 300 |
| 03-high-boundary/unweld-r0.1 | 1918 | brute_force | 20.01 | 300 |
| 03-high-boundary/unweld-r1.0 | 19200 | brute_force | 22.02 | 300 |
| 03-high-boundary | 57600 | brute_force | 20.62 | 300 |
| 03-high-boundary/unweld-r0.001 | 18 | paper_base | 0.01 | 1 |
| 03-high-boundary/unweld-r0.01 | 192 | paper_base | 0.12 | 2 |
| 03-high-boundary/unweld-r0.1 | 1918 | paper_base | 1.05 | 17 |
| 03-high-boundary/unweld-r1.0 | 19200 | paper_base | 10.92 | 170 |
| 03-high-boundary | 57600 | paper_base | 32.65 | 510 |
| 03-high-boundary/unweld-r0.001 | 18 | paper_robust | 0.03 | 6 |
| 03-high-boundary/unweld-r0.01 | 192 | paper_robust | 0.13 | 8 |
| 03-high-boundary/unweld-r0.1 | 1918 | paper_robust | 1.21 | 38 |
| 03-high-boundary/unweld-r1.0 | 19200 | paper_robust | 12.90 | 344 |
| 03-high-boundary | 57600 | paper_robust | 43.08 | 1024 |
| 03-high-boundary/unweld-r0.001 | 18 | ray_retry | 0.02 | 3 |
| 03-high-boundary/unweld-r0.01 | 192 | ray_retry | 0.11 | 4 |
| 03-high-boundary/unweld-r0.1 | 1918 | ray_retry | 1.02 | 19 |
| 03-high-boundary/unweld-r1.0 | 19200 | ray_retry | 11.17 | 172 |
| 03-high-boundary | 57600 | ray_retry | 37.12 | 512 |


## Slice heatmaps

![01-typical slice64x36](figures/heatmap__01-typical__slice64x36__brute_force-paper_robust.png)

![01-typical/small-hole slice64x36](figures/heatmap__01-typical__small-hole__slice64x36__brute_force-paper_robust.png)

![02-edge-vertex slice64x36](figures/heatmap__02-edge-vertex__slice64x36__paper_robust-ray_retry.png)

![02-edge-vertex/aligned-slice-64x36 slice64x36](figures/heatmap__02-edge-vertex__aligned-slice-64x36__slice64x36__paper_robust-ray_retry.png)

![02-edge-vertex/offset-1e-06 slice64x36](figures/heatmap__02-edge-vertex__offset-1e-06__slice64x36__paper_robust-ray_retry.png)

![03-high-boundary slice64x36](figures/heatmap__03-high-boundary__slice64x36__brute_force-ray_retry.png)

![03-high-boundary/soup-shrink-0.7 slice64x36](figures/heatmap__03-high-boundary__soup-shrink-0.7__slice64x36__brute_force-ray_retry.png)

![03-high-boundary/unweld-r1.0 slice64x36](figures/heatmap__03-high-boundary__unweld-r1.0__slice64x36__brute_force-ray_retry.png)

![01-typical slice128x72](figures/heatmap__01-typical__slice128x72__brute_force-paper_robust.png)

![01-typical slice256x144](figures/heatmap__01-typical__slice256x144__brute_force-paper_robust.png)

![02-edge-vertex slice128x72](figures/heatmap__02-edge-vertex__slice128x72__paper_robust-ray_retry.png)

![02-edge-vertex slice256x144](figures/heatmap__02-edge-vertex__slice256x144__paper_robust-ray_retry.png)

![03-high-boundary slice128x72](figures/heatmap__03-high-boundary__slice128x72__brute_force-ray_retry.png)

![03-high-boundary slice256x144](figures/heatmap__03-high-boundary__slice256x144__brute_force-ray_retry.png)

