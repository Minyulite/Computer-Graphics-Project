add_executable(device_selection_tests device_selection_tests.cpp)
target_link_libraries(device_selection_tests PRIVATE winding_vulkan)
add_test(NAME device_selection COMMAND device_selection_tests)

add_executable(memory_tracker_tests memory_tracker_tests.cpp)
target_link_libraries(memory_tracker_tests PRIVATE winding_vulkan)
add_test(NAME memory_tracker COMMAND memory_tracker_tests)

add_executable(testcase_input_tests testcase_input_tests.cpp)
target_link_libraries(testcase_input_tests PRIVATE winding_inputs)
target_include_directories(testcase_input_tests SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
add_test(NAME testcase_inputs COMMAND testcase_input_tests
    "${PROJECT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/input-fixtures/$<CONFIG>")

add_executable(slice_motion_tests slice_motion_tests.cpp)
target_link_libraries(slice_motion_tests PRIVATE winding_inputs)
add_test(NAME slice_motion COMMAND slice_motion_tests)

add_executable(boundary_tests boundary_tests.cpp)
target_link_libraries(boundary_tests PRIVATE winding_inputs)
add_test(NAME oriented_boundary COMMAND boundary_tests)

add_executable(robust_topology_tests robust_topology_tests.cpp)
target_link_libraries(robust_topology_tests PRIVATE winding_inputs)
add_test(NAME robust_topology COMMAND robust_topology_tests)

add_executable(evaluation_metrics_tests evaluation_metrics_tests.cpp)
target_link_libraries(evaluation_metrics_tests PRIVATE winding_evaluation)
add_test(NAME evaluation_metrics COMMAND evaluation_metrics_tests)

add_executable(comparison_view_tests comparison_view_tests.cpp)
target_link_libraries(comparison_view_tests PRIVATE winding_visualization)
add_test(NAME comparison_view COMMAND comparison_view_tests)
add_test(NAME comparison_cli COMMAND "${CMAKE_COMMAND}" "-DWINDING_LAB=$<TARGET_FILE:winding_lab>"
    "-DCASE_PATH=${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" -P "${CMAKE_CURRENT_SOURCE_DIR}/comparison_cli.cmake")
add_test(NAME benchmark_cli COMMAND "${CMAKE_COMMAND}" "-DWINDING_LAB=$<TARGET_FILE:winding_lab>"
    "-DCASE_PATH=${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" -P "${CMAKE_CURRENT_SOURCE_DIR}/benchmark_cli.cmake")

# Explicitly opt in: these exercise the real shader, driver, synchronization,
# readback, and bounds guards and require the project's Vulkan device features.
if(WINDING_ENABLE_GPU_TESTS)
    add_executable(cooperative_fallback_gpu_tests cooperative_fallback_gpu_tests.cpp)
    target_link_libraries(cooperative_fallback_gpu_tests PRIVATE winding_algorithms)
    add_test(NAME cooperative_fallback_gpu COMMAND cooperative_fallback_gpu_tests "${PROJECT_BINARY_DIR}/shaders")
    set_tests_properties(cooperative_fallback_gpu PROPERTIES LABELS gpu TIMEOUT 120)
    add_executable(benchmark_gpu_tests benchmark_gpu_tests.cpp)
    target_link_libraries(benchmark_gpu_tests PRIVATE winding_evaluation)
    target_include_directories(benchmark_gpu_tests SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
    add_dependencies(benchmark_gpu_tests winding_brute_force_fp32_shader winding_ray_retry_shader)
    add_test(NAME benchmark_gpu COMMAND benchmark_gpu_tests "${PROJECT_BINARY_DIR}/shaders" "${CMAKE_CURRENT_BINARY_DIR}/benchmark/$<CONFIG>")
    set_tests_properties(benchmark_gpu PROPERTIES LABELS gpu TIMEOUT 120)
    add_executable(resource_reuse_gpu_tests resource_reuse_gpu_tests.cpp)
    target_link_libraries(resource_reuse_gpu_tests PRIVATE winding_algorithms)
    add_dependencies(resource_reuse_gpu_tests winding_brute_force_fp32_shader winding_paper_base_shader winding_paper_robust_shader winding_ray_retry_shader)
    add_test(NAME resource_reuse_gpu COMMAND resource_reuse_gpu_tests "${PROJECT_BINARY_DIR}/shaders")
    set_tests_properties(resource_reuse_gpu PROPERTIES LABELS gpu TIMEOUT 120)
    add_test(NAME evaluation_cli COMMAND "${CMAKE_COMMAND}" "-DWINDING_LAB=$<TARGET_FILE:winding_lab>"
        "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/evaluation-cli/$<CONFIG>" -P "${CMAKE_CURRENT_SOURCE_DIR}/evaluation_cli.cmake")
    set_tests_properties(evaluation_cli PROPERTIES LABELS gpu TIMEOUT 180)
    add_executable(surface_distance_gpu_tests surface_distance_gpu_tests.cpp)
    target_link_libraries(surface_distance_gpu_tests PRIVATE winding_algorithms)
    add_dependencies(surface_distance_gpu_tests winding_surface_distance_shader)
    add_test(NAME surface_distance_gpu COMMAND surface_distance_gpu_tests "${WINDING_SURFACE_DISTANCE_SPV}")
    set_tests_properties(surface_distance_gpu PROPERTIES LABELS gpu TIMEOUT 120)
    add_executable(evaluation_gpu_tests evaluation_gpu_tests.cpp)
    target_link_libraries(evaluation_gpu_tests PRIVATE winding_evaluation)
    target_include_directories(evaluation_gpu_tests SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
    add_dependencies(evaluation_gpu_tests winding_surface_distance_shader winding_brute_force_fp32_shader winding_brute_force_fp64_shader winding_paper_robust_shader winding_ray_retry_shader)
    add_test(NAME evaluation_gpu COMMAND evaluation_gpu_tests "${PROJECT_BINARY_DIR}/shaders" "${CMAKE_CURRENT_BINARY_DIR}/evaluation/$<CONFIG>")
    set_tests_properties(evaluation_gpu PROPERTIES LABELS gpu TIMEOUT 120)
    add_test(NAME evaluation_aligned_slice COMMAND winding_lab --evaluate
        --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --slice --resolution 32 18 --validation
        --output "${CMAKE_CURRENT_BINARY_DIR}/evaluation/$<CONFIG>/aligned.csv")
    add_test(NAME evaluation_unwelded COMMAND winding_lab --evaluate
        --case "${PROJECT_SOURCE_DIR}/testcases/03-high-boundary/case.json" --validation
        --output "${CMAKE_CURRENT_BINARY_DIR}/evaluation/$<CONFIG>/unwelded.csv")
    set_tests_properties(evaluation_aligned_slice evaluation_unwelded PROPERTIES LABELS gpu TIMEOUT 180)
    add_executable(ray_retry_gpu_tests ray_retry_gpu_tests.cpp)
    target_link_libraries(ray_retry_gpu_tests PRIVATE winding_algorithms)
    add_dependencies(ray_retry_gpu_tests winding_ray_retry_shader)
    add_test(NAME ray_retry_gpu COMMAND ray_retry_gpu_tests "${WINDING_RAY_RETRY_SPV}" "${PROJECT_SOURCE_DIR}")
    set_tests_properties(ray_retry_gpu PROPERTIES LABELS gpu TIMEOUT 180)
    add_test(NAME ray_retry_unwelded COMMAND winding_lab --ray-retry
        --case "${PROJECT_SOURCE_DIR}/testcases/03-high-boundary/case.json" --compare-fp64 --validation)
    add_test(NAME ray_retry_case COMMAND winding_lab --ray-retry
        --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --compare-fp64 --validation)
    set_tests_properties(ray_retry_unwelded ray_retry_case PROPERTIES LABELS gpu TIMEOUT 120)
    add_executable(paper_robust_gpu_tests paper_robust_gpu_tests.cpp)
    target_link_libraries(paper_robust_gpu_tests PRIVATE winding_algorithms)
    add_dependencies(paper_robust_gpu_tests winding_paper_robust_shader)
    add_test(NAME paper_robust_gpu COMMAND paper_robust_gpu_tests "${WINDING_PAPER_ROBUST_SPV}" "${PROJECT_SOURCE_DIR}")
    set_tests_properties(paper_robust_gpu PROPERTIES LABELS gpu TIMEOUT 180)
    add_test(NAME paper_robust_unwelded COMMAND winding_lab --paper-robust
        --case "${PROJECT_SOURCE_DIR}/testcases/03-high-boundary/case.json" --compare-fp64 --validation)
    add_test(NAME paper_robust_case COMMAND winding_lab --paper-robust
        --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --compare-fp64 --validation)
    set_tests_properties(paper_robust_unwelded paper_robust_case PROPERTIES LABELS gpu TIMEOUT 120)
    add_executable(paper_precision_gpu_tests paper_precision_gpu_tests.cpp)
    target_link_libraries(paper_precision_gpu_tests PRIVATE winding_algorithms)
    add_dependencies(paper_precision_gpu_tests winding_paper_base_shader)
    add_test(NAME paper_precision_gpu COMMAND paper_precision_gpu_tests "${WINDING_PAPER_BASE_SPV}" "${PROJECT_SOURCE_DIR}")
    set_tests_properties(paper_precision_gpu PROPERTIES LABELS gpu TIMEOUT 120)
    add_executable(paper_base_gpu_tests paper_base_gpu_tests.cpp)
    target_link_libraries(paper_base_gpu_tests PRIVATE winding_algorithms)
    add_dependencies(paper_base_gpu_tests winding_paper_base_shader)
    add_test(NAME paper_base_gpu COMMAND paper_base_gpu_tests "${WINDING_PAPER_BASE_SPV}")
    set_tests_properties(paper_base_gpu PROPERTIES LABELS gpu TIMEOUT 120)
    add_test(NAME paper_base_case COMMAND winding_lab --paper-base
        --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --compare-fp64 --validation)
    set_tests_properties(paper_base_case PROPERTIES LABELS gpu TIMEOUT 120)
    add_executable(ray_query_gpu_tests ray_query_gpu_tests.cpp)
    target_link_libraries(ray_query_gpu_tests PRIVATE winding_algorithms)
    add_dependencies(ray_query_gpu_tests winding_ray_query_shader)
    add_test(NAME ray_query_gpu COMMAND ray_query_gpu_tests "${WINDING_RAY_QUERY_SPV}")
    set_tests_properties(ray_query_gpu PROPERTIES LABELS gpu TIMEOUT 120)
    add_test(NAME ray_query_self_check COMMAND winding_lab --ray-query-check --validation)
    add_test(NAME ray_query_case COMMAND winding_lab --ray-query-check
        --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --validation)
    set_tests_properties(ray_query_self_check ray_query_case PROPERTIES LABELS gpu TIMEOUT 60)
    add_executable(brute_force_gpu_tests brute_force_gpu_tests.cpp)
    target_link_libraries(brute_force_gpu_tests PRIVATE winding_algorithms)
    add_dependencies(brute_force_gpu_tests winding_brute_force_fp32_shader winding_brute_force_fp64_shader)
    add_test(NAME brute_force_gpu COMMAND brute_force_gpu_tests "${PROJECT_BINARY_DIR}/shaders")
    set_tests_properties(brute_force_gpu PROPERTIES LABELS gpu TIMEOUT 120)
    foreach(count 1 63 64 65 1025 2073600)
        add_test(NAME compute_check_${count} COMMAND winding_lab
            --compute-check --elements ${count} --validation)
        set_tests_properties(compute_check_${count} PROPERTIES LABELS gpu TIMEOUT 60)
    endforeach()
    if(WIN32)
        add_executable(comparison_gpu_tests comparison_gpu_tests.cpp)
        target_link_libraries(comparison_gpu_tests PRIVATE winding_visualization)
        add_dependencies(comparison_gpu_tests winding_comparison_shader)
        add_test(NAME comparison_gpu COMMAND comparison_gpu_tests "${WINDING_COMPARISON_SPV}" "${CMAKE_CURRENT_BINARY_DIR}/comparison/$<CONFIG>")
        add_test(NAME comparison_initial COMMAND winding_lab --viewer
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18 --hidden --frames 2 --validation
            --capture "${CMAKE_CURRENT_BINARY_DIR}/comparison/$<CONFIG>/initial.ppm"
            --output "${CMAKE_CURRENT_BINARY_DIR}/comparison/$<CONFIG>/initial.csv")
        add_test(NAME comparison_slider COMMAND winding_lab --viewer --slider-test --resize-test
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18 --hidden --frames 12 --validation
            --capture "${CMAKE_CURRENT_BINARY_DIR}/comparison/$<CONFIG>/slider.ppm"
            --output "${CMAKE_CURRENT_BINARY_DIR}/comparison/$<CONFIG>/slider.csv")
        set_tests_properties(comparison_gpu comparison_initial comparison_slider PROPERTIES LABELS gpu TIMEOUT 180)
        add_test(NAME comparison_base COMMAND "${CMAKE_COMMAND}" "-DWINDING_LAB=$<TARGET_FILE:winding_lab>"
            "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/comparison-base/$<CONFIG>" -P "${CMAKE_CURRENT_SOURCE_DIR}/comparison_base.cmake")
        set_tests_properties(comparison_base PROPERTIES LABELS gpu TIMEOUT 180)
        foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES CMAKE_BUILD_TYPE)
            file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/${config}")
        endforeach()
        add_test(NAME ray_retry_heatmap COMMAND winding_lab --heatmap --method ray_retry
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18
            --compare-fp64 --hidden --frames 2 --validation
            --capture "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/retry-pair.ppm"
            --output "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/retry-pair.csv")
        add_test(NAME ray_retry_slider COMMAND winding_lab --heatmap --method ray_retry --interactive --slider-test
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18
            --hidden --frames 12 --resize-test --validation
            --capture "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/retry-slider.ppm"
            --output "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/retry-slider.csv")
        set_tests_properties(ray_retry_heatmap ray_retry_slider PROPERTIES LABELS gpu TIMEOUT 120)
        add_test(NAME paper_robust_heatmap COMMAND winding_lab --heatmap --method paper_robust
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18
            --compare-fp64 --hidden --frames 2 --validation
            --capture "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/robust-pair.ppm"
            --output "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/robust-pair.csv")
        add_test(NAME paper_robust_slider COMMAND winding_lab --heatmap --method paper_robust --interactive --slider-test
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18
            --hidden --frames 12 --resize-test --validation
            --capture "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/robust-slider.ppm"
            --output "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/robust-slider.csv")
        set_tests_properties(paper_robust_heatmap paper_robust_slider PROPERTIES LABELS gpu TIMEOUT 120)
        add_test(NAME paper_base_heatmap COMMAND winding_lab --heatmap --method paper_base
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18
            --compare-fp64 --hidden --frames 2 --validation
            --capture "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/pair.ppm"
            --output "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/pair.csv")
        add_test(NAME paper_base_slider COMMAND winding_lab --heatmap --method paper_base --interactive --slider-test
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18
            --hidden --frames 12 --resize-test --validation
            --capture "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/slider.ppm"
            --output "${CMAKE_CURRENT_BINARY_DIR}/paper-captures/$<CONFIG>/slider.csv")
        set_tests_properties(paper_base_heatmap paper_base_slider PROPERTIES LABELS gpu TIMEOUT 120)
        add_executable(interactive_slice_tests interactive_slice_tests.cpp)
        target_link_libraries(interactive_slice_tests PRIVATE winding_visualization)
        add_dependencies(interactive_slice_tests winding_heatmap_shader)
        add_test(NAME interactive_slice COMMAND interactive_slice_tests "${WINDING_HEATMAP_SPV}"
            "${CMAKE_CURRENT_BINARY_DIR}/slider-captures/$<CONFIG>/synthetic.ppm")
        set_tests_properties(interactive_slice PROPERTIES LABELS gpu TIMEOUT 60)
        add_test(NAME interactive_case COMMAND winding_lab --heatmap --interactive --slider-test
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18
            --hidden --frames 12 --resize-test --validation
            --capture "${CMAKE_CURRENT_BINARY_DIR}/slider-captures/$<CONFIG>/octahedron.ppm"
            --output "${CMAKE_CURRENT_BINARY_DIR}/slider-captures/$<CONFIG>/octahedron.csv")
        set_tests_properties(interactive_case PROPERTIES LABELS gpu TIMEOUT 60)
        add_executable(heatmap_window_tests heatmap_window_tests.cpp)
        target_link_libraries(heatmap_window_tests PRIVATE winding_visualization)
        target_include_directories(heatmap_window_tests SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
        add_dependencies(heatmap_window_tests winding_heatmap_shader)
        add_test(NAME heatmap_window COMMAND heatmap_window_tests "${WINDING_HEATMAP_SPV}"
            "${CMAKE_CURRENT_BINARY_DIR}/heatmap-captures/$<CONFIG>")
        set_tests_properties(heatmap_window PROPERTIES LABELS gpu TIMEOUT 60)
        add_test(NAME heatmap_case COMMAND winding_lab --heatmap
            --case "${PROJECT_SOURCE_DIR}/testcases/02-edge-vertex/case.json" --resolution 32 18
            --hidden --frames 2 --validation)
        set_tests_properties(heatmap_case PROPERTIES LABELS gpu TIMEOUT 60)
        add_test(NAME gradient_window COMMAND winding_lab --gradient --hidden --frames 12 --resize-test --verify-gradient --validation)
        set_tests_properties(gradient_window PROPERTIES LABELS gpu TIMEOUT 60)
    endif()
endif()
