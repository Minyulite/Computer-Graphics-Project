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

set(heatmap_spv "${CMAKE_CURRENT_BINARY_DIR}/heatmap.comp.spv")
add_custom_command(
    OUTPUT "${heatmap_spv}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror "-I${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/visualization/heatmap.comp" -o "${heatmap_spv}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/visualization/heatmap.comp" "${CMAKE_CURRENT_SOURCE_DIR}/common/view_font.glsl"
    VERBATIM
)
add_custom_target(winding_heatmap_shader DEPENDS "${heatmap_spv}")
set(WINDING_HEATMAP_SPV "${heatmap_spv}" PARENT_SCOPE)

set(comparison_spv "${CMAKE_CURRENT_BINARY_DIR}/comparison.comp.spv")
add_custom_command(
    OUTPUT "${comparison_spv}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror "-I${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/visualization/comparison.comp" -o "${comparison_spv}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/visualization/comparison.comp" "${CMAKE_CURRENT_SOURCE_DIR}/common/view_font.glsl"
    VERBATIM
)
add_custom_target(winding_comparison_shader DEPENDS "${comparison_spv}")
set(WINDING_COMPARISON_SPV "${comparison_spv}" PARENT_SCOPE)

set(ray_query_spv "${CMAKE_CURRENT_BINARY_DIR}/intersections.comp.spv")
add_custom_command(
    OUTPUT "${ray_query_spv}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror
        "${CMAKE_CURRENT_SOURCE_DIR}/ray_query/intersections.comp" -o "${ray_query_spv}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ray_query/intersections.comp"
    VERBATIM
)
add_custom_target(winding_ray_query_shader DEPENDS "${ray_query_spv}")
set(WINDING_RAY_QUERY_SPV "${ray_query_spv}" PARENT_SCOPE)

set(paper_base_spv "${CMAKE_CURRENT_BINARY_DIR}/paper_base.comp.spv")
add_custom_command(
    OUTPUT "${paper_base_spv}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror "-I${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/paper_base/winding.comp" -o "${paper_base_spv}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/paper_base/winding.comp" "${CMAKE_CURRENT_SOURCE_DIR}/common/solid_angle_fp32.glsl"
    VERBATIM
)
add_custom_target(winding_paper_base_shader DEPENDS "${paper_base_spv}")
set(WINDING_PAPER_BASE_SPV "${paper_base_spv}" PARENT_SCOPE)

set(paper_robust_spv "${CMAKE_CURRENT_BINARY_DIR}/paper_robust.comp.spv")
add_custom_command(
    OUTPUT "${paper_robust_spv}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror "-I${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/paper_robust/winding.comp" -o "${paper_robust_spv}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/paper_robust/winding.comp" "${CMAKE_CURRENT_SOURCE_DIR}/common/solid_angle_fp32.glsl" "${CMAKE_CURRENT_SOURCE_DIR}/common/ray_proximity.glsl"
    VERBATIM
)
add_custom_target(winding_paper_robust_shader DEPENDS "${paper_robust_spv}")
set(WINDING_PAPER_ROBUST_SPV "${paper_robust_spv}" PARENT_SCOPE)

set(ray_retry_spv "${CMAKE_CURRENT_BINARY_DIR}/ray_retry.comp.spv")
add_custom_command(
    OUTPUT "${ray_retry_spv}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror "-I${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/ray_retry/winding.comp" -o "${ray_retry_spv}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ray_retry/winding.comp" "${CMAKE_CURRENT_SOURCE_DIR}/common/solid_angle_fp32.glsl" "${CMAKE_CURRENT_SOURCE_DIR}/common/ray_proximity.glsl"
    VERBATIM
)
add_custom_target(winding_ray_retry_shader DEPENDS "${ray_retry_spv}")
set(WINDING_RAY_RETRY_SPV "${ray_retry_spv}" PARENT_SCOPE)

set(surface_distance_spv "${CMAKE_CURRENT_BINARY_DIR}/surface_distance.comp.spv")
add_custom_command(
    OUTPUT "${surface_distance_spv}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror
        "${CMAKE_CURRENT_SOURCE_DIR}/evaluation/surface_distance.comp" -o "${surface_distance_spv}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/evaluation/surface_distance.comp"
    VERBATIM
)
add_custom_target(winding_surface_distance_shader DEPENDS "${surface_distance_spv}")
set(WINDING_SURFACE_DISTANCE_SPV "${surface_distance_spv}" PARENT_SCOPE)

set(direct_fallback_spv "${CMAKE_CURRENT_BINARY_DIR}/direct_fallback.comp.spv")
add_custom_command(OUTPUT "${direct_fallback_spv}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror "-I${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/brute_force/direct_fallback.comp" -o "${direct_fallback_spv}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/brute_force/direct_fallback.comp" "${CMAKE_CURRENT_SOURCE_DIR}/common/solid_angle_fp32.glsl" VERBATIM)
add_custom_target(winding_direct_fallback_shader DEPENDS "${direct_fallback_spv}")
set(WINDING_DIRECT_FALLBACK_SPV "${direct_fallback_spv}" PARENT_SCOPE)

foreach(precision fp32 fp64)
    set(brute_force_spv "${CMAKE_CURRENT_BINARY_DIR}/brute_force_${precision}.comp.spv")
    set(defines)
    if(precision STREQUAL "fp64")
        set(defines -DUSE_FP64=1)
    endif()
    add_custom_command(
        OUTPUT "${brute_force_spv}"
        COMMAND Vulkan::glslc --target-env=vulkan1.3 -Werror ${defines}
            "${CMAKE_CURRENT_SOURCE_DIR}/brute_force/winding.comp" -o "${brute_force_spv}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/brute_force/winding.comp"
        VERBATIM
    )
    add_custom_target(winding_brute_force_${precision}_shader DEPENDS "${brute_force_spv}")
    set(WINDING_BRUTE_FORCE_${precision}_SPV "${brute_force_spv}" PARENT_SCOPE)
endforeach()
