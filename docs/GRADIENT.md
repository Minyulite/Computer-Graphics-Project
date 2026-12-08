# Checkpoint 4: a compute-generated image in a window

## Run the window

From the project root in PowerShell:

```powershell
cmake --preset windows-msvc
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --gradient
```

The window starts with a 960 x 540 client area. Red increases from left to
right, green increases from top to bottom, and blue stays at 0.25. Resize,
maximize, minimize, and restore the window; close it or press Escape to exit.
The terminal should end with zero validation errors and warnings.

This checkpoint uses the native Win32 window API and `VK_KHR_win32_surface`.
It adds no windowing-library download or vcpkg requirement. The window mode
currently supports Windows; other platforms receive an explicit unsupported
message, while the existing headless modes remain available.

## How a pixel reaches the display

```text
gradient.comp: one invocation per pixel in 16 x 16 workgroups
  -> RGBA8 storage image
  -> compute-write to transfer-read image barrier
  -> blit into an acquired swapchain image
  -> transition to presentation layout
  -> present the swapchain image in the window
```

The shader gets the image dimensions through `imageSize`, checks the pixel
bounds, and writes a color with `imageStore`. It uses no mesh data. `--case`
can still inspect a testcase, but does not turn this gradient into a winding
heatmap. [Checkpoint 5](BRUTE_FORCE.md) implements numerical brute-force winding
and CSV export. [Checkpoint 6](HEATMAP.md) shares the renderer to display actual
winding-number heatmaps.

A swapchain is the collection of images that the window system presents. The
application enables the required surface/Win32 instance extensions and the
swapchain device extension only in window mode. It requires a graphics+compute
queue that can present to this specific surface. Headless GPU selection retains
its previous requirements. Window mode checks storage-image/blit support and
uses a supported RGBA8/BGRA8 UNORM format and FIFO presentation.

The channel ramps are written directly to UNORM display values for this simple
demo. This is not a scene-lighting or color-management implementation.

## Synchronization and resizing

The renderer uses one GPU frame in flight for clarity. A fence protects command
buffer and storage-image reuse. An acquire semaphore protects access to the
next swapchain image; the image layout transition uses the matching transfer
stage to preserve that dependency, even though old image contents are discarded.

There is one render-finished semaphore per swapchain image. A submit fence alone
does not establish that the presentation system has finished using its wait
semaphore. Reacquiring that image provides the reuse ordering described in the
[Khronos presentation-semaphore guide](https://docs.vulkan.org/guide/latest/swapchain_semaphore_reuse.html).

Resizing waits for device work, rebuilds the swapchain and size-dependent image
resources, and updates the image descriptor. Zero-sized/minimized windows wait
for messages instead of dispatching a zero-sized workload. Out-of-date and
suboptimal results trigger recreation. Window destruction follows renderer,
device, and surface cleanup, so the native window outlives its Vulkan surface.

## Verification and captures

To validate each computed pixel and exit automatically:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --gradient --frames 12 --resize-test --verify-gradient
```

This exercises two resizes and minimize/restore in a visible window. The hidden
variant exercises the two resizes without displaying a window:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --gradient --hidden --frames 12 --resize-test --verify-gradient
```

Options:

| Option | Behavior |
| --- | --- |
| `--frames N` | Exit after N submitted gradient frames; default is interactive |
| `--hidden` | Hide the window for finite tests; requires `--frames` |
| `--resize-test` | Resize to 713 x 397 and 1120 x 630; also minimize/restore when visible; requires at least 8 frames |
| `--verify-gradient` | Copy every computed image to CPU-readable memory and compare all channels |
| `--capture PATH` | Also verify pixels, then save the final raw GPU gradient as a binary RGB PPM file |

Example capture:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --gradient --frames 2 --capture results/gradient.ppm
```

Captures read the offscreen GPU storage image, not a desktop screenshot. The
verifier checks the expected red/green ramps and constant blue within one byte
of UNORM rounding, with alpha exactly 255. Verification and capture add CPU
readback work; their frame times must not be used as renderer benchmarks.

To enable all real-GPU checks in CTest:

```powershell
cmake --preset windows-msvc -DWINDING_ENABLE_GPU_TESTS=ON
cmake --build --preset debug
ctest --preset debug
```

On Windows this adds the hidden resize/pixel test to the existing compute tests.
Verified on the RTX 3050 Ti Laptop GPU: Debug and Release suites both passed all
nine checks. A visible 12-frame run exercised resize/minimize/restore, rebuilt
the swapchain four times, verified all 12 images, and exited with zero validation
errors/warnings. A GPU capture was also inspected visually. Desktop screenshot
capture was unavailable in the tool session; no desktop-image verification is
claimed. Testcase files were unchanged.

## Files

| File | Responsibility |
| --- | --- |
| `shaders/gradient.comp` | Bounds-checked 2D color-ramp generation |
| `src/visualization/gradient_window.hpp` / `.cpp` | Native window events, storage image, swapchain, presentation, resize handling, readback, and capture |
| `src/vulkan/context.hpp` / `.cpp` | Optional surface ownership, required instance extensions, and window-capable device creation |
| `src/vulkan/device_selection.hpp` / `.cpp` | Presentation requirements applied only to window mode |
| `src/vulkan/shader.hpp` | Shared compiled-shader loading for both compute checkpoints |

Further reference: [Khronos swapchain recreation](https://docs.vulkan.org/tutorial/latest/03_Drawing_a_triangle/04_Swap_chain_recreation.html).
