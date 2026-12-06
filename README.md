# Vulkan Winding-Number Visualization

Interactive heatmaps of generalized winding numbers on 2D slices through 3D
triangle meshes, based on *Fast and Exact Winding Numbers for Triangle Meshes*
by Peiyuan Xie, Christian Hafner, and Chris Wojtan.

Paper: https://doi.org/10.1145/3811339

The research question is whether bounded ray retries can reduce correction cost
while maintaining the required numerical accuracy compared with the paper's
robustness method. All three compared implementations will run on Vulkan.

## Current state

Folder structure, build configuration, and testcase documentation only. There
are no algorithm implementations, generated meshes, shaders, or runnable demo
yet. The three testcase manifests are marked `draft`.

## Layout

```text
src/
  app/                    Application lifecycle and controls
  vulkan/                 Device, resources, synchronization, and ray queries
  mesh/                   OBJ loading, orientation, adjacency, boundary extraction
  algorithms/
    brute_force/          Direct solid-angle summation
    paper_robust/         Paper method with its local robustness correction
    ray_retry/            Bounded ray retries and fallback
  visualization/          Slice controls and heatmap presentation
  evaluation/             GPU timings, numerical comparisons, and result export
shaders/
  brute_force/
  paper_robust/
  ray_retry/
  visualization/
testcases/                OBJ meshes and JSON experiment definitions
tools/generate_testcases/ Procedural mesh and testcase generation
tests/                    Future numerical and implementation checks
results/                  Generated output; ignored by Git
docs/                     Scope, AI-use log, and asset/license records
```

`.gitkeep` files preserve empty directories in Git and can be removed when real
files are added to those directories.

## Build configuration

Requirements: a C++20 compiler, CMake 3.24 or newer, and a Vulkan SDK providing
Vulkan 1.3 or newer and `glslc`. On Windows, use a Visual Studio developer shell
if the compiler is not otherwise available to CMake.

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

At this stage these commands only configure and build the empty scaffold. No
application binary is produced. Runtime device-feature checks and dependencies
will be added with the implementation.

## Experiments

| Case | Comparison | Purpose |
| --- | --- | --- |
| `01-typical` | Brute force vs paper with robustness | Typical-workload accuracy and performance |
| `02-edge-vertex` | Paper with robustness vs bounded retries | Correction cost and accuracy under difficult intersections |
| `03-high-boundary` | Brute force vs bounded retries | Performance limitations as boundary complexity increases |

Each comparison uses the same mesh, slice, sample positions, and heatmap color
scale. Record numerical accuracy and GPU timing alongside the two heatmaps.

See [testcase format](testcases/README.md) for the shared input contract and
[project scope](docs/PROJECT.md) for the agreed boundaries.
