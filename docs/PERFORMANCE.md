# Checkpoint 15: resource reuse and measurement

Build paths remain `build/msvc/bin/Debug/winding_lab.exe` and
`build/msvc/bin/Release/winding_lab.exe`. Close the executable before rebuilding.
Run commands from the repository root.

```powershell
cmake --build --preset release
.\build\msvc\bin\Release\winding_lab.exe --benchmark --case testcases/02-edge-vertex/case.json --resolution 64 36 --warmup 1 --iterations 5 --no-validation --output results/performance/closed.json
```

`--benchmark` uses the manifest pair, or a distinct `--methods A B` pair drawn
from `brute_force`, `paper_base`, `paper_robust`, and `ray_retry`. Both methods
receive every point in the same FP32-effective slice. No downsampling, surface
exclusion, FP64 reference, window, capture, or accuracy test enters this timing.
Use `--evaluate` separately to check numerical accuracy. Invalid values are
counted, retained in the value fingerprint, and do not make a timing run pass
the accuracy criteria.

Both evaluators persist through warmups and measured iterations. The order
alternates AB/BA for measured runs. The JSON contains individual observations,
min/median/mean/p95/max, setup wall time, query-generation time, GPU/driver/build
information, settings, work counters, submission counts, allocation calls and
repeat-value fingerprints. A fingerprint is a diagnostic, not a proof of
accuracy. Defaults are one warmup and five measured iterations. `--warmup`
accepts 0..10, `--iterations` 1..100, and `--dispatch-limit` 1..256 (default 64).
Zero warmups deliberately includes the first allocation in the first sample.

GPU times use completed timestamp queries, respecting the queue's valid bits
and timestamp period. All-command boundaries and an execution barrier after
each marker prevent following work overtaking a marker. See the Vulkan
[timestamp specification](https://docs.vulkan.org/refpages/latest/refpages/source/vkCmdWriteTimestamp2.html).
Times include instrumentation, synchronization and shader dispatch overhead;
they are not isolated arithmetic throughput. Per-phase totals exclude upload
and readback, which have separate fields. Evaluator wall time includes packing,
submission, waits and readback; outer run wall time also includes counter
aggregation. Process CPU time includes all application threads and can be zero
for short runs because the OS timer is coarse. It excludes time spent waiting
without consuming CPU, and is null when unavailable. GPU means are compared
with the 16.6 ms target; this alone does not certify an interactive frame rate.

Run performance measurements without other GPU tests or viewers running. Use
Release with validation disabled for performance and validation enabled for
correctness. Laptop clocks, power state and temperature affect repeated runs.

## Reused resources and bounded work

All four evaluators retain mesh data and pipelines. Live windows retain them
through cancellation even before the first completed slice. Query, result,
staging, direction and patch buffers are reused when the required sizes match.
Changed sizes replace the workspace after pending work completes. Buffer
content is initialized for each job; partial results are never published.

Command buffers group up to 64 records per submit instead of waiting after
every dispatch. The CPU still yields between recordings and completed batches.
Cancellation discards unsubmitted commands; already submitted work completes
before referenced resources can be reused. This is not GPU preemption.

Brute force defaults to 2,048 queries by 128 faces per dispatch. Ray methods
request 1,024 queries, with adaptive bounds on ray/patch work (16,777,216) and
cone query/edge pairs (262,144). Robust patch capacity remains 64. Retry stops
scheduling when GPU flags show that all active queries are resolved. Direct
fallback is scheduled only when a GPU flag requests it, using the flagged query
count to bound face tiles. Triangle/cone order within each query and winding
shader arithmetic are unchanged. These choices reduce overhead; the number of
boundary contributions still grows with the boundary size.

## Memory accounting

The tracker records actual allocation sizes passed to `vkAllocateMemory`, not
requested buffer payloads. It classifies input mesh storage, working buffers,
acceleration structures and display resources. Device-local classification
uses the selected memory type; a host-visible allocation can also be device-local.
Each benchmark method gets a separate allocation pass with the other method
destroyed. Peaks include construction scratch and live workspaces. Allocation
and free counts must balance after each isolated pass. Paired-cache totals are
also reported, but are not substituted for isolated-method measurements.

The target comparison uses **256,000,000 bytes** of tracked device-local
overhead, excluding each method's original mesh vertex/index allocations.
Boundary/topology metadata, acceleration storage, scratch and staging on a
device-local heap count as overhead. All-heap peaks are reported separately.
Display copies count as display overhead. Descriptor/pipeline/query-pool
internals, driver-private allocations and swapchain images are outside the
tracker. Window profiles separately estimate current swapchain image payloads
as width × height × 4 × image count; this is not an allocation measurement.
Consequently a tracked pass is not proof of total physical VRAM consumption.

## Window latency and loading

```powershell
.\build\msvc\bin\Release\winding_lab.exe --viewer --case testcases/02-edge-vertex/case.json --resolution 64 36 --profile results/performance/viewer.json
```

Close the window to save the JSON. It separates first-field publication,
completed update publication times, display-compute GPU time, frame-command
GPU time, submission wall time and tracked memory. Publication includes the
calculation and field upload; first publication includes initial setup.
Publication is not physical monitor scanout. Frame submission wall time can
include presentation throttling and fence waits. Display cost depends on the
window size independently of the winding query resolution. Captures add image
readback and are marked in the profile. Neither display timing nor its reciprocal
is the rate of new winding slices.

The first uncomputed field now shows a gray checkerboard with **LOADING**.
Computed NaN/Inf values remain magenta. During later updates, the last complete
field and plane remain visible until the new pair finishes.
