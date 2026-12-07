# AI-use log

Record substantive AI assistance and the team's verification of it throughout
the project. Team members must be able to explain the code they adopt.

| Date | Tool | Assistance | Review / verification |
| --- | --- | --- | --- |
| 2026-12-06 | Codex | Created repository folders, CMake scaffold, project notes, and an OBJ + JSON testcase contract. No algorithm implementation or generated mesh was added. | Team review pending; scaffold checks are reported in the associated chat. |
| 2026-12-07 | Codex | Implemented checkpoint 1: Vulkan startup, capability-based GPU selection, validation diagnostics, CLI, MSVC CMake presets, setup documentation, and device-selection regression checks. | Corrected the enumeration helper's typed null pointer after the first compile. Debug/Release builds and CTest passed; 11 CLI/startup scenarios passed on the RTX 3050 Ti Laptop GPU, with zero Vulkan validation errors/warnings on successful startup runs. Team source review pending. |

For later entries, include affected files, any corrections to AI suggestions,
numerical comparisons, and relevant paper/specification checks.
