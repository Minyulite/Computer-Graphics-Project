# Checkpoint 3: first compute shader

## Run it

From the repository root in PowerShell:

```powershell
cmake --preset windows-msvc
cmake --build --preset debug
.\build\msvc\bin\Debug\winding_lab.exe --compute-check
```

The default command checks 1,025 output values. Expected output includes:

```text
Dispatch: 17 workgroups x 64 invocations
Requested values: 1025, untouched guard values: 79
First values: 7 10 13 16 19 22 25 28
Last value: 3079
Compute check PASSED: all requested values match; guard values are unchanged.

Shutdown complete. Validation errors: 0, warnings: 0
```

Use `--elements N` to change the size:

```powershell
.\build\msvc\bin\Debug\winding_lab.exe --compute-check --elements 65
.\build\msvc\bin\Debug\winding_lab.exe --compute-check --elements 2073600
```

The element count must be positive and fit the selected device's dispatch and
storage-buffer limits. This is an integer smoke test, not winding-number
evaluation or a measurement of the project's 1080p performance target. `--case`
still only inspects inputs; it does not feed geometry into this shader.

## What the shader does

`shaders/compute_check.comp` contains one compute entry point. CMake invokes the
SDK's `glslc` to compile it to SPIR-V targeting Vulkan 1.3. The application loads
that module, binds one storage buffer, and dispatches one-dimensional workgroups
of 64 invocations each.

Each invocation receives its own `gl_GlobalInvocationID.x`, called `index` in
the shader, and writes `values[index] = 3 * index + 7`. The CPU supplies the
requested count as a four-byte push constant. There is no CPU loop launching an
individual shader call for each element: `vkCmdDispatch` launches the groups.

For 1,025 elements, 17 groups launch 1,088 invocations. The final 63 invocations
return without writing because their index is outside the requested count.

`layout(set = 0, binding = 0)` connects the whole output buffer to the shader,
similar to `@group(0) @binding(0)` in the WebGPU labs. `values[index]` chooses an
element inside that buffer. The binding number does not select the element.

## Data flow and synchronization

```text
Fill GPU storage buffer with a sentinel pattern
  -> transfer-write to compute-write barrier
Dispatch compute shader
  -> transfer/compute-write to transfer-read barrier
Copy the GPU buffer into a host-visible readback buffer
  -> transfer-write to host-read barrier
Submit commands and wait for a fence
Map readback memory; invalidate the whole allocation if non-coherent
Compare every requested value and every guard value on the CPU
```

The GPU storage buffer includes padding up to the dispatched invocation count
plus 16 extra guard words. Its initial contents are set by `vkCmdFillBuffer`.
The harness checks that all positions outside the requested range retain that
pattern. This catches missing bounds checks as well as wrong output values.
Padding covers the entire final workgroup, so testing a shader with its usual
count guard removed does not itself run past the allocated buffer.

The copy barrier includes both transfer writes and shader writes: the guard
region still contains the initial transfer fill. The fence establishes command
completion before CPU access. Non-coherent host memory additionally requires
cache invalidation. The current laptop selected host-coherent readback memory;
the non-coherent path is implemented but was not exercised on that memory type.

`Buffer` owns its buffer and dedicated allocation, with cleanup on exceptions.
The compute job waits for pending submission work before releasing its command,
descriptor, and pipeline resources. All those resources are destroyed before
the owning Vulkan context. More sophisticated allocation can be added when
actual workloads need many resources.

## Shader files at runtime

Each executable has a sibling `shaders/compute_check.comp.spv`. The build copies
the compiled shader there even when only GLSL changes. On Windows, lookup uses
the running executable's actual location, so the terminal's current directory
and PATH-based launching do not determine the shader path.

When moving the executable, move its `shaders/` directory with it. Missing files
and invalid SPIR-V file size/magic produce errors. These checks do not replace
full SPIR-V validation; the compiled module was separately checked using the
SDK's `spirv-val --target-env vulkan1.3`.

## Tests

The existing CTest checks remain available without real-GPU tests. To opt into
the six GPU integration tests on a suitable machine:

```powershell
cmake --preset windows-msvc -DWINDING_ENABLE_GPU_TESTS=ON
cmake --build --preset debug
ctest --preset debug
```

The GPU tests explicitly enable Vulkan and synchronization validation and cover
counts `1`, `63`, `64`, `65`, `1025`, and `2073600`. These include partial and
complete workgroups. They require the project's device features and the SDK
validation layer. To turn them off, configure with
`-DWINDING_ENABLE_GPU_TESTS=OFF`. The cache retains this choice across builds.

Verified on the RTX 3050 Ti Laptop GPU: the Debug and Release suites passed with
all eight checks enabled. Additional manual checks covered relocation, spaces
in the executable path, PATH-based launching, missing/corrupt shader files,
invalid counts, and device-limit rejection. Deliberately incorrect shaders in an
ignored build fixture were rejected for both wrong arithmetic and overwritten
guard values. The source shader and testcase inputs were not altered by those
fault-injection checks.

## Files and next step

| File | Responsibility |
| --- | --- |
| `shaders/compute_check.comp` | Integer sequence and per-invocation bounds check |
| `shaders/CMakeLists.txt` | GLSL-to-SPIR-V build rule |
| `src/vulkan/buffer.hpp` / `.cpp` | Buffer allocation, mapping, invalidation, and ownership |
| `src/vulkan/compute_check.hpp` / `.cpp` | Descriptor/pipeline setup, commands, barriers, submission, readback, and verification |
| `src/app/main.cpp` | Compute-check options and executable-relative shader lookup |
| `src/CMakeLists.txt` | Copy compiled modules beside the application |

This compute check does not draw a heatmap or evaluate winding numbers, and its
runtime is not a GPU benchmark. [Checkpoint 4](GRADIENT.md) adds the optional
compute-gradient window.

References: [Khronos synchronization examples](https://docs.vulkan.org/guide/latest/synchronization_examples.html)
and [Vulkan memory specification](https://docs.vulkan.org/spec/latest/chapters/memory.html).
