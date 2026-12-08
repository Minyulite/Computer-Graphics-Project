add_library(winding_vulkan STATIC
    vulkan/context.cpp
    vulkan/device_selection.cpp
    vulkan/buffer.cpp
    vulkan/compute_check.cpp
    vulkan/submission.cpp
    vulkan/memory_tracker.cpp
)
target_include_directories(winding_vulkan PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(winding_vulkan PUBLIC Vulkan::Vulkan)

add_library(winding_inputs STATIC app/testcase.cpp app/slice_motion.cpp mesh/mesh.cpp mesh/boundary.cpp mesh/robust_topology.cpp)
target_include_directories(winding_inputs PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(winding_inputs SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")

add_library(winding_algorithms STATIC algorithms/brute_force/brute_force.cpp algorithms/ray_query/ray_scene.cpp algorithms/paper_base/paper_base.cpp algorithms/paper_robust/paper_robust.cpp algorithms/ray_retry/ray_retry.cpp algorithms/surface_distance/surface_distance.cpp)
target_link_libraries(winding_algorithms PUBLIC winding_vulkan winding_inputs)
add_dependencies(winding_algorithms winding_direct_fallback_shader)

add_library(winding_evaluation STATIC evaluation/metrics.cpp evaluation/evaluate.cpp evaluation/benchmark.cpp)
target_link_libraries(winding_evaluation PUBLIC winding_algorithms)
target_include_directories(winding_evaluation SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")

add_library(winding_visualization STATIC visualization/gradient_window.cpp visualization/heatmap_window.cpp visualization/comparison_view.cpp)
target_link_libraries(winding_visualization PUBLIC winding_vulkan winding_algorithms)
target_include_directories(winding_visualization SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
if(WIN32)
    target_link_libraries(winding_visualization PRIVATE user32)
endif()
add_executable(winding_lab app/main.cpp app/brute_force_run.cpp app/heatmap_run.cpp app/comparison_run.cpp app/ray_query_check.cpp)
target_link_libraries(winding_lab PRIVATE winding_vulkan winding_inputs winding_algorithms winding_visualization winding_evaluation)
set_target_properties(winding_lab PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
)

# Always check the runtime copy, including builds where only GLSL has changed.
# TARGET_FILE_DIR does not introduce a target dependency with CMP0112 NEW.
add_custom_target(winding_runtime_shaders
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:winding_lab>/shaders"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_COMPUTE_CHECK_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/compute_check.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_GRADIENT_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/gradient.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_BRUTE_FORCE_fp32_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/brute_force_fp32.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_BRUTE_FORCE_fp64_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/brute_force_fp64.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_HEATMAP_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/heatmap.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_COMPARISON_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/comparison.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_RAY_QUERY_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/intersections.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_PAPER_BASE_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/paper_base.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_PAPER_ROBUST_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/paper_robust.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_RAY_RETRY_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/ray_retry.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_SURFACE_DISTANCE_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/surface_distance.comp.spv"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${WINDING_DIRECT_FALLBACK_SPV}" "$<TARGET_FILE_DIR:winding_lab>/shaders/direct_fallback.comp.spv"
    VERBATIM
)
add_dependencies(winding_runtime_shaders winding_shaders winding_gradient_shader winding_brute_force_fp32_shader winding_brute_force_fp64_shader winding_heatmap_shader winding_comparison_shader winding_ray_query_shader winding_paper_base_shader winding_paper_robust_shader winding_ray_retry_shader winding_surface_distance_shader)
add_dependencies(winding_lab winding_runtime_shaders)
add_dependencies(winding_runtime_shaders winding_direct_fallback_shader)

foreach(target winding_vulkan winding_inputs winding_algorithms winding_visualization winding_evaluation winding_lab)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
