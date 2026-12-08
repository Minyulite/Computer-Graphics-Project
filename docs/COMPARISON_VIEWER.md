# Checkpoint 14: linked 3D comparison viewer

`--viewer` displays the testcase's two research methods on the same slice,
together with a rotatable 3D mesh, a translucent slice plane, and an absolute
method-difference heatmap. One slider moves the slice along its normal.

## Run it

From the repository root in PowerShell, using the usual build paths:

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --viewer --case testcases/02-edge-vertex/case.json --resolution 64 36
```

For Release, build with `cmake --build --preset release` and use
`build/msvc/bin/Release/winding_lab.exe`. It defaults to validation disabled.
By default, the manifest chooses the method pair:

| Testcase family | First method | Second method |
| --- | --- | --- |
| `01-typical` | brute_force | paper_robust |
| `02-edge-vertex` | paper_robust | ray_retry |
| `03-high-boundary` | brute_force | ray_retry |

To compare the uncorrected method with the paper's correction, select a pair
for this viewer session using **`--methods A B`**:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --viewer --methods paper_base paper_robust --case testcases/02-edge-vertex/case.json --resolution 64 36
```

Replace `paper_robust` with `ray_retry` to compare the uncorrected method with
the retry extension. Any two distinct names from `brute_force`, `paper_base`,
`paper_robust`, and `ray_retry` can be selected, in either order. The option is
viewer-only; it does not edit the manifest or alter the formal `--evaluate`
pair. Without it, the original manifest pair is used.

The uncorrected panel is labelled **BASE**. It uses the current stable FP32
cone arithmetic, but applies no local robustness correction or retries. Thus
this comparison isolates robustness behavior, without restoring checkpoint 9's
older precision problem. `ROBUST` applies local correction; `RETRY` uses bounded
direction changes. Correct, unambiguous queries can look identical across all
three methods. Non-finite BASE queries and their differences remain magenta.

The initial view is the manifest's original slice. Resolution changes preserve
its physical extent. Start with small grids: paired evaluation includes two
complete computations, and the brute-force method visits every triangle.
Checkpoint 15 adds persistent workspaces and batched submissions. Uncomputed
panes show a gray **LOADING** checkerboard; computed invalid values remain
magenta. Add `--profile results/viewer.json` to export update/display timing and
tracked allocations when closing the window. See [performance](PERFORMANCE.md)
for timing scope and full-resolution limits.

## Panels and controls

The window opens at 1280 x 800 and resizes with a two-by-two layout:

| Upper left | Upper right |
| --- | --- |
| 3D mesh and slice plane | First method's winding heatmap |
| **Lower left:** second method's heatmap | **Lower right:** absolute difference |

- Drag with the left mouse button **inside MESH** to orbit the camera.
- Use the mouse wheel over MESH to zoom. Press **C** to reset the camera.
- Drag the bottom slider or use the arrow keys to move the slice. **R/Home**
  restores its original position; **Escape** closes the window.

Camera motion changes only the view, without recalculating winding values.
Slice motion evaluates both methods at identical effective FP32 coordinates.
When both finish, the plane, both heatmaps and their difference update together.
The slider thumb follows the requested position immediately; the title shows
requested and displayed offsets plus `calculating`/`ready`. While calculating,
the plane and plots retain the last completed slice. Superseded calculations
are cancelled between completed GPU submissions. Initial evaluator setup is
synchronous and can briefly delay input processing.

Blue mesh surfaces face the camera; orange surfaces face away. The translucent
green rectangle shows the finite slice domain, with depth occlusion against
the nearest mesh surface. A narrow yellow contour highlights where that plane
meets the visible mesh. This is a surface view, rather than volumetric winding
rendering. Mesh and slice share a display-only normalization of the effective
FP32 geometry; numerical evaluation retains the original coordinates.

## Colors and difference scale

Winding panels retain the fixed purple-to-teal-to-yellow scale from 0 to 1.
Positive slice-u points right and positive slice-v points up. Finite values
outside the display range are clipped for coloring; CSV values retain them.

`ABS DIFF` is **`abs(first_method - second_method)`**, computed from their
returned numerical values before conversion for display. Its fixed linear
scale defaults to `[0, 0.0001]`: dark means zero and orange means the maximum
or greater. The maximum is printed on its color bar and in the window title.
An optional explicit scale is useful when inspecting smaller differences:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --viewer --case testcases/01-typical/case.json --resolution 64 36 --error-max 1e-7
```

The scale stays fixed across slice updates. It must be a positive normal FP32
number. Magenta marks a non-finite winding or a difference whose input is
invalid; two invalid method values do not appear to agree at zero.

These are raw fields: no distance exclusions or FP64 reference are evaluated
in the viewer. A small method difference alone does not prove either result
correct. Use [`--evaluate`](EVALUATION.md) for the shared surface mask and
reference-based numerical gates. The viewer does not require Float64 support.

## Export and captures

Add `--output results/comparison.csv` to export the **last completed displayed
slice** when closing. A requested but unfinished slice is never exported.
If the window closes before any completed slice, no numerical CSV is written.

```text
query_index,x,y,z,METHOD_A_w,METHOD_B_w,abs_difference,METHOD_A_flags,METHOD_B_flags
```

Positions and numerical values retain double output formatting, with winding
precision determined by the underlying FP32 methods. Existing robust/retry
flag definitions apply in their respective columns, including base `paper_flags`
when selected; brute-force flags are 0. Names/order follow the selected pair.
Non-finite values remain `nan`/`inf`. The other method/evaluation CSV schemas
remain unchanged.

`--capture PATH` writes the last rendered GPU image as RGB PPM. For a finite
headless capture of the original slice:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --viewer --case testcases/02-edge-vertex/case.json --resolution 32 18 --hidden --frames 2 --capture results/comparison.ppm --output results/comparison.csv
```

The diagnostic `--slider-test --frames 12` exercises orbit/zoom, slice movement
and stale cancellation; `--resize-test` additionally exercises resizing.
Do not combine `--viewer` with another execution mode, `--method`, `--precision`,
or `--compare-fp64`. `--interactive` is optional because the viewer is already
interactive. `--error-max` applies only to this viewer.

## Implementation and limits

The existing Vulkan compute-image/swapchain renderer is reused. A separate
static display BLAS/TLAS renders the nearest mesh surface using compute ray
queries; shader depth comparison blends the finite plane. It is built once
per window, without rebuilding for camera or slice changes. The camera/plane
parameters and displayed fields are updated only after the previous frame's
fence completes. Ray-method evaluators persist across completed updates;
brute force retains its existing per-job setup. Evaluator resources are released
before the owning Vulkan context.

This adds display geometry, acceleration-structure and image storage. Final
memory accounting and resource/submission optimization remain checkpoint 15.
Frame presentation, paired winding evaluation and whole update latency have
different costs; printed winding batch times are not end-to-end frame times.

| File | Responsibility |
| --- | --- |
| `src/app/comparison_run.*` | Manifest pair, cached evaluators, atomic completed fields, difference and final CSV |
| `src/visualization/comparison_view.*` | Display normalization, linked plane, camera and panel layout |
| `src/visualization/gradient_window.cpp` | Shared window/input, display AS/descriptors, frame-safe uploads and presentation |
| `shaders/visualization/comparison.comp` | 3D surface/plane shading, method plots, difference and legends |
| `shaders/common/view_font.glsl` | Original display glyphs |
| `tests/comparison_*` | Geometry/camera/layout, CLI, GPU colors/3D, independent camera and latest-slice checks |

See [PROGRESS.md](PROGRESS.md) for verification and remaining work. Testcase
inputs and the winding algorithms are unchanged.

At checkpoint 14 delivery on 2026-12-08 on the RTX 3050 Ti Laptop GPU,
Debug/Release builds and all 46 then-enabled CTests passed with zero validation errors/warnings in successful
GPU checks. Four actual initial/final slice exports agree with analytic values
and are byte-identical between configurations. Three additional viewer runs
match evaluation exports exactly. GPU captures were visually inspected, and
comparison SPIR-V validates for Vulkan 1.3 without Float64 capability.

The method-override follow-up adds an off-surface octant-triangle regression:
BASE returns NaN for a +X singular cone, while ROBUST and RETRY return the
analytic value `1/8`. Tests exercise both corrected choices, reversed ordering,
preserved flags/invalid differences, and an unchanged manifest. Fixtures live
under `build/msvc/tests/comparison-base/`, not in the repository testcase data.
All six comparison checks pass in Debug and Release after this follow-up, with
zero Vulkan validation errors/warnings. Twenty invalid CLI combinations are
rejected. The advertised 64 x 36 octahedron command was checked separately:
its 2,304 BASE/ROBUST values match, and the corrected values match the analytic
answer. Six singular-query exports preserve BASE NaNs and corrected `1/8`
values, including both pair orders; the regression capture was inspected.
