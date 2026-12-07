add_library(winding_vulkan STATIC
    vulkan/context.cpp
    vulkan/device_selection.cpp
    vulkan/buffer.cpp
    vulkan/compute_check.cpp
)
target_include_directories(winding_vulkan PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(winding_vulkan PUBLIC Vulkan::Vulkan)

add_library(winding_inputs STATIC app/testcase.cpp mesh/mesh.cpp)
target_include_directories(winding_inputs PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(winding_inputs SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")

add_executable(winding_lab app/main.cpp visualization/gradient_window.cpp)
target_link_libraries(winding_lab PRIVATE winding_vulkan winding_inputs)
if(WIN32)
    target_link_libraries(winding_lab PRIVATE user32)
endif()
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
    VERBATIM
)
add_dependencies(winding_runtime_shaders winding_shaders winding_gradient_shader)
add_dependencies(winding_lab winding_runtime_shaders)

foreach(target winding_vulkan winding_inputs winding_lab)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
