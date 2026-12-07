add_executable(device_selection_tests device_selection_tests.cpp)
target_link_libraries(device_selection_tests PRIVATE winding_vulkan)
add_test(NAME device_selection COMMAND device_selection_tests)

add_executable(testcase_input_tests testcase_input_tests.cpp)
target_link_libraries(testcase_input_tests PRIVATE winding_inputs)
target_include_directories(testcase_input_tests SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")
add_test(NAME testcase_inputs COMMAND testcase_input_tests
    "${PROJECT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/input-fixtures/$<CONFIG>")
