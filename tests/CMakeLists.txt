add_executable(device_selection_tests device_selection_tests.cpp)
target_link_libraries(device_selection_tests PRIVATE winding_vulkan)
add_test(NAME device_selection COMMAND device_selection_tests)

add_executable(testcase_input_tests testcase_input_tests.cpp)
target_link_libraries(testcase_input_tests PRIVATE winding_inputs)
target_include_directories(testcase_input_tests SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
add_test(NAME testcase_inputs COMMAND testcase_input_tests
    "${PROJECT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/input-fixtures/$<CONFIG>")

# Explicitly opt in: these exercise the real shader, driver, synchronization,
# readback, and bounds guards and require the project's Vulkan device features.
if(WINDING_ENABLE_GPU_TESTS)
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
        add_test(NAME gradient_window COMMAND winding_lab --gradient --hidden --frames 12 --resize-test --verify-gradient --validation)
        set_tests_properties(gradient_window PROPERTIES LABELS gpu TIMEOUT 60)
    endif()
endif()
