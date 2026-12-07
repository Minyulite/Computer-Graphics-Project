# AI-use log

Record substantive AI assistance and the team's verification of it throughout
the project. Team members must be able to explain the code they adopt.

| Date | Tool | Assistance | Review / verification |
| --- | --- | --- | --- |
| 2026-12-06 | Codex | Created repository folders, CMake scaffold, project notes, and an OBJ + JSON testcase contract. No algorithm implementation or generated mesh was added. | Team review pending; scaffold checks are reported in the associated chat. |
| 2026-12-07 | Codex | Implemented checkpoint 1: Vulkan startup, capability-based GPU selection, validation diagnostics, CLI, MSVC CMake presets, setup documentation, and device-selection regression checks. | Corrected the enumeration helper's typed null pointer after the first compile. Debug/Release builds and CTest passed; 11 CLI/startup scenarios passed on the RTX 3050 Ti Laptop GPU, with zero Vulkan validation errors/warnings on successful startup runs. Team source review pending. |
| 2026-12-07 | Codex | Implemented checkpoint 2: JSON/OBJ/CSV input loading, topology and slice diagnostics, `--case` inspection, and input regression/integration checks. Vendored unmodified nlohmann/json v3.12.0 with its MIT license and verified published header hash. | Replaced deprecated C++20 `u8path` usage with explicit UTF-8 path construction. Debug/Release builds and both CTest checks passed; all 24 manifests and 20 available mesh references checked, with four documented missing scaling meshes deferred. Nine input CLI scenarios passed; a Release case run with validation reported zero errors/warnings. Testcase inputs were unchanged. Team source review pending. |

For later entries, include affected files, any corrections to AI suggestions,
numerical comparisons, and relevant paper/specification checks.
