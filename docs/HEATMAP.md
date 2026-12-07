# Checkpoint 6: display a winding-number slice

The Windows application now shows actual Vulkan winding results as a heatmap.
It first calculates the slice using checkpoint 5, then opens a resizable window.
Close the window or press Escape to exit.

[Checkpoint 7](SLIDER.md) adds opt-in `--interactive` slice movement. The
commands below retain the static single-calculation behavior.

## Start here

From the repository root in PowerShell:

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --case testcases/02-edge-vertex/case.json --resolution 128 72
```

The octahedron's slice at `z=1` appears as a yellow diamond on a purple
background. These colors represent winding near 1 inside and 0 outside.
Resolution is explicit because brute force at the manifest's 1920 x 1080
resolution can take substantial time. Increasing resolution produces more
samples and a smoother boundary, while increasing computation cost.

To compare precision modes on the same points:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --case testcases/02-edge-vertex/case.json --resolution 64 36 --compare-fp64
```

The left panel is FP32 and the right panel is FP64. Each panel has its own label
and the same color scale. This is a development comparison between brute-force
precision modes. The paper and retry algorithms are still pending.

Use `--precision fp64` for a single FP64 panel instead. FP64 evaluation and
`--compare-fp64` require the selected GPU's enabled `shaderFloat64` feature.

## Read the image

| Display | Meaning |
| --- | --- |
| Purple | Winding 0 |
| Teal | Winding 0.5 |
| Yellow | Winding 1 |
| Magenta | A non-finite result, such as an ambiguous surface query |
| Dark border | Space outside the displayed slice |

The palette has three fixed control colors, with linear interpolation between
them. It does not rescale to each field's minimum and maximum. Finite values
below 0 or above 1 use the endpoint colors. The actual winding values remain
unclamped in the numerical reports and CSV. Small FP32 rounding errors around
zero therefore do not turn the outside region into a separate color.

Slice `+u` points right and `+v` points up. CSV row zero is at the negative-v
side, so the viewer flips the vertical row order for display. The physical
slice extent determines the displayed proportions, even if the sampling
resolution has a different width/height ratio. Resizing the window adds or
removes dark borders; it preserves physical proportions and uses the same
samples. Nearest-neighbor display makes the current sample cells visible.

For an open-mesh field with fractional values, try:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --case testcases/03-high-boundary/variants/soup-shrink-0.7/case.json --resolution 128 72
```

## Capture and numerical export

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --case testcases/02-edge-vertex/case.json --resolution 64 36 --compare-fp64 --frames 2 --capture results/heatmap.ppm --output results/heatmap.csv
```

`--capture` saves the last compute-generated image as RGB8 PPM, including both
panels, labels, and color bars. This is the source image sent to the swapchain,
not a desktop screenshot. It excludes OS window decoration. The application
creates the capture's parent directory when needed. PPM needs an image viewer
that supports that format; the window itself is the direct way to see results.

CSV export keeps numerical values and query coordinates with the same format
and ordering as [checkpoint 5](BRUTE_FORCE.md). FP64 CSV values remain double
precision. For display only, both fields are converted to float for the shared
color shader and then to 8-bit color. A matching pair of heatmaps cannot expose
all numerical errors; use the reported errors and exported values too.

Window options also include `--hidden --frames N` for finite GPU integration
runs and `--resize-test --frames 12` for resize handling. A visible resize test
also exercises minimize/restore. `--verify-gradient` applies to the gradient
demo only; the heatmap's colors and orientation have a separate integration test.

## Computation and timing boundary

The pipeline in this checkpoint is:

```text
OBJ + slice -> Vulkan brute force -> numerical readback/report/optional CSV
           -> upload display values -> Vulkan color shader -> window/capture
```

The calculation runs once before the window appears. Presentation frames
recolor and display those completed samples. This is **not yet real-time
winding recomputation**, and window presentation speed is not reported as
algorithm throughput. Moving a slice is not implemented yet. Numerical GPU
timings still cover the bounded computation batches described in checkpoint 5;
display upload, color mapping, presentation, and capture are separate work.

This first visualization deliberately uses the existing numerical readback
path. A later implementation can keep winding buffers on the GPU and add
interactive slice controls, acceleration, and full-workload frame measurements.
The 1920 x 1080 / 16.6 ms target remains unverified. Near-surface distance
exclusion and the pending testcase concerns remain necessary before final
experimental conclusions.

## Implementation and checks

| File | Responsibility |
| --- | --- |
| `src/app/main.cpp` | Heatmap CLI, one-time slice calculation, and display-field preparation |
| `src/app/brute_force_run.hpp` / `.cpp` | Return numerical results as well as printing/exporting them |
| `src/visualization/heatmap_window.hpp` / `.cpp` | Display-field contract, validation, physical-aspect layout |
| `src/visualization/gradient_window.cpp` | Shared native window, Vulkan image renderer, swapchain, readback, capture, and gradient compatibility |
| `shaders/visualization/heatmap.comp` | Fixed palette, nearest-neighbor sampling, vertical orientation, labels and bars |
| `tests/heatmap_window_tests.cpp` | Known-value GPU image checks, comparison/single panels, resize/capture, orientation, aspect, invalid metadata |

The existing opt-in GPU test switch now also enables `heatmap_window` and
`heatmap_case`. The image fixture uses known values 0, 0.5, 1, out-of-range
values, NaN, and infinity to check the captured colors and spatial arrangement.
The case test exercises the application from testcase loading through winding
evaluation and window presentation. Existing gradient and numerical tests
remain enabled.

Verified on 2026-12-07 with the RTX 3050 Ti Laptop GPU: Debug and Release builds
and all 12 enabled CTests passed with zero validation errors/warnings. Captured
octahedron and open-soup fields were visually inspected. A visible 12-frame run
completed four swapchain creations through resize/minimize/restore. The headless
saved-sample path still passed for FP32 and FP64. Invalid CLI combinations were
rejected, and the new shader passed `spirv-val --target-env vulkan1.3`.
