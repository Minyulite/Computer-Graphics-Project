# Checkpoint 1: Vulkan startup and device capabilities

## What works now

`winding_lab` is a command-line C++20 program. It creates a Vulkan instance,
enumerates physical GPUs, checks project requirements, selects a suitable GPU,
creates a logical device and compute queue, prints a report, and destroys those
objects in reverse order. The default command submits no GPU work and opens no
window.

Checkpoint 2 adds `--case PATH` for testcase inspection before Vulkan startup;
see [input-loading instructions](INPUTS.md).
Checkpoint 3 adds `--compute-check` for a real GPU dispatch and buffer readback;
see [compute instructions](COMPUTE.md). The default startup-only command still
submits no compute work.
Checkpoint 4 adds the optional Windows `--gradient` window; see
[window instructions](GRADIENT.md). Startup-only and input-inspection modes
remain available without a window.
Checkpoint 5 adds `--brute-force --case PATH`, optional FP64 reference checks,
and slice CSV export; see [brute-force instructions](BRUTE_FORCE.md).
Checkpoint 6 adds `--heatmap --case PATH --resolution W H` for winding-number
images, optional paired precision views, and capture; see [heatmap instructions](HEATMAP.md).
Checkpoint 7 adds `--heatmap --interactive` for the live slice slider; see
[slider instructions](SLIDER.md), including the separate development build.
Checkpoint 8 adds `--ray-query-check` for GPU acceleration-structure builds
and intersection diagnostics; see [ray-query instructions](RAY_QUERY.md).
Checkpoint 9 adds `--paper-base` and `--heatmap --method paper_base`, including
the live slider. See [paper-base instructions](PAPER_BASE.md) for commands and
the uncorrected method's measured numerical limitations.
Checkpoint 10 improves FP32 boundary-cone accuracy; see the
[numerical-stability instructions](NUMERICAL_STABILITY.md) for regression and
reproduction commands and the remaining exact singularity.
Checkpoint 11 adds `--paper-robust` and `--heatmap --method paper_robust`, including
live mode. See [paper-robust instructions](PAPER_ROBUST.md) for correction,
fallback, CSV flags, and validation limits.
Checkpoint 12 adds `--ray-retry` and `--heatmap --method ray_retry`, including live
mode. See [ray-retry instructions](RAY_RETRY.md) for schedules, cone recomputation,
fallback, counters and current limitations.
Checkpoint 13 adds headless `--evaluate` for the manifest's method pair, shared
distance exclusions, numerical gates and CSV/JSON reports. See
[accuracy evaluation instructions](EVALUATION.md).
Checkpoint 14 adds `--viewer` for the 3D mesh/plane, linked slice slider, paired
research methods and absolute difference. See [viewer instructions](COMPARISON_VIEWER.md).
Checkpoint 15 adds persistent evaluation buffers, batched submissions,
`--benchmark` for warm timing/isolated memory, and `--profile` for window costs.
See [performance instructions](PERFORMANCE.md). The standard build paths are unchanged.

## Build and run on Windows

Use CMake 3.24 or newer, Visual Studio 2022 with the C++ desktop tools and Windows
SDK, and a Vulkan SDK with Vulkan 1.3 or newer and `glslc`. These tools were
already installed on the development machine. This checkpoint downloads no
dependencies and does not need GLFW or a vcpkg toolchain.

From the repository root in PowerShell:

```powershell
cmake --preset windows-msvc
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --info
ctest --preset debug
```

The configure preset pins the Visual Studio 2022 generator and x64 architecture
and uses `build/msvc/`. This avoids the old MinGW compiler and cached generator
issues from the graphics labs. In VS Code with CMake Tools, select the
`windows-msvc` configure preset and the `debug` build preset. No global PATH or
machine-specific checked-in toolchain path is needed for this preset.

Release commands:

```powershell
cmake --build --preset release
.\build\msvc\bin\Release\winding_lab.exe --info
ctest --preset release
```

Other toolchains can use ordinary `cmake -S . -B <separate-build-directory>`
configuration. Do not reuse a directory configured with a different generator
or compiler. Other platforms have not been verified in this checkpoint.

## Options

| Option | Behavior |
| --- | --- |
| No options, or `--info` | Initialize Vulkan and print the capability report |
| `--case PATH` | Load and inspect a ready JSON testcase, its OBJ mesh, and optional CSV samples, then initialize Vulkan |
| `--compute-check` | Verify a simple integer compute shader and guard region through GPU readback |
| `--elements N` | Set the compute-check element count; requires `--compute-check` |
| `--gradient` | Open the Windows compute-gradient viewer; Escape or close exits |
| `--device INDEX` | Request a GPU by the index in the report; requirements still apply |
| `--validation` | Require Khronos validation and synchronization validation |
| `--no-validation` | Disable validation explicitly |
| `--help` | Print usage without initializing Vulkan |

Debug defaults to validation enabled; Release defaults to disabled. If the
validation layer is missing in a Debug run, the program fails with an actionable
message. Vulkan validation errors make the run fail, including errors during
shutdown. Warnings are printed and counted separately.

## GPU requirements and selection

Required for this implementation path:

- Vulkan 1.3 or newer.
- `VK_KHR_acceleration_structure`, `VK_KHR_ray_query`, and
  `VK_KHR_deferred_host_operations` device extensions.
- `accelerationStructure`, `rayQuery`, `bufferDeviceAddress`, and
  `synchronization2` features.
- A compute queue with valid GPU timestamp support.

FP64 is queried and enabled if supported; it is optional for the FP32 methods.
The FP64 brute-force mode requires it explicitly. Enabling a feature is
separate from querying support, so device creation uses a fresh feature chain
containing the features needed by this project.

The application filters unsupported devices first, then prefers a discrete GPU,
FP64 support, and larger device-local heap capacity, in that order. It does not
assume that device 0 is the NVIDIA GPU. A manual override that selects an
unsupported device fails with the reasons for rejection. The report's heap
capacity is not a measurement of currently free VRAM.

## Source walkthrough

| File | Responsibility |
| --- | --- |
| `src/app/main.cpp` | Parse options, own the application lifetime, and return a failure code on errors |
| `src/vulkan/context.hpp` / `.cpp` | Create/destroy Vulkan objects, collect capabilities, receive validation messages, and print the report |
| `src/vulkan/device_selection.hpp` / `.cpp` | Describe requirements and choose among capability records |
| `tests/device_selection_tests.cpp` | Exercise selection with simulated devices, including an unsuitable first GPU and a discrete GPU missing ray queries |
| `CMakePresets.json` | Reproducible Windows generator, architecture, build, and test settings |

A physical device represents the available hardware. A logical device is the
application's configured connection to that hardware, with explicitly enabled
features. A queue is where later checkpoints will submit GPU commands. Creating
them successfully proves startup works; it does not measure shader performance.

## Verification boundary

Verified on 2026-12-07 with Visual Studio 2022 (MSVC 19.42), Vulkan SDK
1.4.357, and the RTX 3050 Ti Laptop GPU using NVIDIA driver 610.62. Debug and
Release builds passed, device-selection CTest passed in both configurations,
and 11 CLI/startup checks passed. Successful Vulkan startup runs reported zero
validation errors and warnings. Unsupported Intel GPU selection and invalid
arguments were rejected with failure exit codes.

Verify Debug startup with validation, Release startup, device-selection tests,
and rejection of unsupported or invalid device overrides. Actual numerical
algorithms, timestamps around GPU work, barriers for resources, shaders, and
heatmaps belong to later checkpoints. Testcase loading is covered by
[checkpoint 2](INPUTS.md), and the first compute dispatch is covered by
[checkpoint 3](COMPUTE.md). Window presentation is covered by
[checkpoint 4](GRADIENT.md).

Implementation references:

- [Khronos: enabling features](https://docs.vulkan.org/guide/latest/enabling_features.html)
- [Khronos: validation overview](https://docs.vulkan.org/guide/latest/validation_overview.html)
- [Acceleration-structure extension dependencies](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_acceleration_structure.html)
