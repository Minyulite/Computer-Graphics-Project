set(compute_check_source "${CMAKE_CURRENT_SOURCE_DIR}/compute_check.comp")
set(compute_check_spv "${CMAKE_CURRENT_BINARY_DIR}/compute_check.comp.spv")
add_custom_command(
    OUTPUT "${compute_check_spv}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror
        "${compute_check_source}" -o "${compute_check_spv}"
    DEPENDS "${compute_check_source}"
    COMMENT "Compiling compute_check.comp to SPIR-V"
    VERBATIM
)
add_custom_target(winding_shaders DEPENDS "${compute_check_spv}")
set(WINDING_COMPUTE_CHECK_SPV "${compute_check_spv}" PARENT_SCOPE)

set(gradient_spv "${CMAKE_CURRENT_BINARY_DIR}/gradient.comp.spv")
add_custom_command(
    OUTPUT "${gradient_spv}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror
        "${CMAKE_CURRENT_SOURCE_DIR}/gradient.comp" -o "${gradient_spv}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/gradient.comp"
    VERBATIM
)
add_custom_target(winding_gradient_shader DEPENDS "${gradient_spv}")
set(WINDING_GRADIENT_SPV "${gradient_spv}" PARENT_SCOPE)
