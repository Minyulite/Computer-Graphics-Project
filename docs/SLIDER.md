# Checkpoint 7: live slice-position slider

The heatmap can now recalculate its FP32 winding field while you move the slice.
The window continues processing input between bounded GPU batches, and only the
latest requested slice is published. FP64 reference views remain separate.

## Run it

With no running executable locking the regular build output:

```powershell
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --heatmap --interactive --case testcases/02-edge-vertex/case.json --resolution 64 36
```

A running copy of the original Debug executable prevented replacing it during
development. The completed slider build is therefore also available in a
separate directory, so the existing calculation can continue:

```powershell
.\build\slider-msvc\bin\Debug\winding_lab.exe --heatmap --interactive --case testcases/02-edge-vertex/case.json --resolution 64 36
```

To reproduce that separate build:

```powershell
cmake -S . -B build/slider-msvc -G "Visual Studio 17 2022" -A x64 -DWINDING_ENABLE_GPU_TESTS=ON
cmake --build build/slider-msvc --config Debug
ctest --test-dir build/slider-msvc -C Debug --output-on-failure
```

Use configuration `Release` in both build and test commands for that suite.
The standard CMake presets remain available after the original application
releases its executable. Launch commands must use the new build's executable
to access the slider.

## Controls and the meaning of the slider

| Control | Action |
| --- | --- |
| Drag the bottom gray slider | Move the slice continuously through the mesh |
| Left/Down arrow | Decrease the offset by 0.5% of the slider range |
| Right/Up arrow | Increase the offset by 0.5% of the slider range |
| R or Home | Return to the original manifest slice |
| Escape or close | Cancel current work and exit |

The slice moves along its unit normal `n = normalize(axis_u x axis_v)`:

```text
new_origin = original_origin + offset * n
```

The offset is in mesh/world units. It starts at zero. The range projects the
mesh onto that normal, includes the original plane, and adds a margin beyond
both ends. The basis, physical extent, and sample resolution remain fixed.
This supports oblique slices too; it does not rotate the cutting plane.

For the octahedron testcase, the original plane is `z=1`. Offset `-1` moves it
to `z=0`, producing a larger diamond. The positive endpoint is offset `1.2`,
or `z=2.2`, beyond the mesh, where winding is approximately zero everywhere.

The window title distinguishes **requested** and **displayed** offsets. While
calculation is pending, the previous complete field stays visible. The slider
thumb follows the request immediately. Before the first field completes, the
image is a non-finite placeholder and the title says `calculating`.

## Preview and reference modes

`--interactive` requires `--heatmap`, an explicit `--resolution W H`, primary
FP32, and no `--compare-fp64`. Start with `64 36`; use `32 18` for less GPU
work or a higher resolution for more detail. Sampling stays at the selected
resolution while dragging. The current preview limit is 2,073,600 points.

The FP64/reference commands from [checkpoint 6](HEATMAP.md) remain available
without `--interactive`. They do not run on each slider movement. The fixed
palette, physical proportions, and positive-v-up orientation are shared by
both modes. No testcase files are modified by moving a slice.

The slider produces live updates, but the brute-force algorithm still visits
every face for every query. It rebuilds its job resources and uploads inputs
for each requested calculation. This is a responsive preview, not evidence
that 1920 x 1080 fits within 16.6 ms. The paper/retry algorithms and a persistent
GPU evaluation path are still needed for the later performance work.

## What happens when you drag quickly

Calculation and presentation share one host thread and Vulkan queue. Between
completed bounded batches, a callback polls window input and occasionally
renders the current field. A changed request cancels the old job before its
next batch; partial sums are discarded. The newest request starts next.
The callback also runs during CPU query generation and input packing.

This avoids concurrent unsynchronized access to a Vulkan queue. Cancellation
does not interrupt a shader halfway through a dispatch. It waits for that
bounded submission to complete before releasing its buffers. Uploads and
pipeline creation still have some unavoidable synchronous setup cost.

Updating display values waits for the previous rendering fence before writing
the host-visible field buffer. A cancelled or stale result never overwrites
the completed field. The numerical routine uses the same FP32-rounded input
contract and solid-angle shader as before.

## Capture, CSV, and a finite exercise

```powershell
.\build\slider-msvc\bin\Debug\winding_lab.exe --heatmap --interactive --case testcases/02-edge-vertex/case.json --resolution 64 36 --capture results/slider.ppm --output results/slider.csv
```

On exit, CSV contains the **last completed displayed slice**, using its actual
FP32-rounded query coordinates. Cancelled partial results are not exported.
The output directory must exist unless the image capture creates it first.
The PPM contains the last rendered frame, including the slider. If you close
while a new position is pending, the field can be older than the requested
thumb position; its CSV coordinates identify the completed slice. With no
completed field, neither a winding CSV nor a heatmap capture is saved.

For a finite integration exercise, add:

```text
--frames 12 --slider-test --resize-test --validation
```

This drags toward one endpoint, changes the request while evaluating it, and
verifies that the positive endpoint completes while stale work is cancelled.
Add `--hidden` for an automated run. A visible resize exercise also minimizes
and restores the window. In interactive mode the frame limit waits for the
latest queued field and a final rendering, so the total can exceed that limit.
Presentation frames and accepted-job timings are diagnostics; they do not
account for every cancelled attempt and are not the final benchmark.

## Verification and source map

Verified on 2026-12-07 on the RTX 3050 Ti Laptop GPU: Debug and Release builds
in `build/slider-msvc` and all 15 enabled CTests passed with zero validation
errors/warnings. Tests cover oblique translation, GPU cancellation and queue
reuse, mouse dragging, keyboard movement/reset, latest-result selection,
resize/capture, and closing during evaluation. Existing numerical and static
viewer tests still pass. A visible run completed two fields, cancelled a stale
request, and exercised minimize/restore. Its final CSV had 2,304 points at
FP32-rounded `z=2.2`, all with winding near zero. GPU captures were inspected.

| File | Responsibility |
| --- | --- |
| `src/app/slice_motion.hpp` / `.cpp` | Unit normal, projected range, translated origin |
| `src/app/heatmap_run.hpp` / `.cpp` | Static/live orchestration, candidate/displayed results, final CSV |
| `src/visualization/heatmap_window.hpp` / `.cpp` | Live-view contract, slider geometry, layout |
| `src/visualization/gradient_window.cpp` | Mouse/keyboard input, cooperative event/render loop, fence-safe field replacement |
| `src/algorithms/brute_force/brute_force.hpp` / `.cpp` | Optional continuation callback and safe whole-job cancellation |
| `shaders/visualization/heatmap.comp` | Slider track/handle alongside the existing palette |
| `tests/interactive_slice_tests.cpp` | Latest-field image, input, reset, close, and cancellation checks |
| `tests/slice_motion_tests.cpp` | Known axis-aligned and oblique geometry checks |
