if(NOT DEFINED WINDING_LAB OR NOT DEFINED CASE_PATH)
    message(FATAL_ERROR "Pass WINDING_LAB and CASE_PATH")
endif()
set(count 0)
foreach(arguments IN ITEMS "--heatmap" "--evaluate" "--compare-fp64" "--precision;fp32" "--method;ray_retry" "--verify-gradient"
    "--error-max;0" "--error-max;-1" "--error-max;nan" "--error-max;inf" "--error-max;1e-50" "--error-max;1e-40"
    "--methods;paper_base" "--methods;unknown;paper_robust" "--methods;paper_base;paper_base"
    "--methods;paper_base;paper_robust;--methods;paper_base;ray_retry")
    execute_process(COMMAND "${WINDING_LAB}" --viewer --case "${CASE_PATH}" --resolution 16 9 ${arguments}
        RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 20)
    if(NOT code EQUAL 1 OR NOT errors MATCHES "Error:" OR output MATCHES "Logical device")
        message(FATAL_ERROR "Invalid viewer options were not rejected before startup: ${arguments}\n${output}\n${errors}")
    endif()
    math(EXPR count "${count}+1")
endforeach()
foreach(arguments IN ITEMS "--viewer;--resolution;16;9" "--viewer;--case;${CASE_PATH}" "--error-max;1" "--methods;paper_base;paper_robust")
    execute_process(COMMAND "${WINDING_LAB}" ${arguments} RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 20)
    if(NOT code EQUAL 1 OR NOT errors MATCHES "Error:" OR output MATCHES "Logical device")
        message(FATAL_ERROR "Incomplete viewer options were not rejected: ${arguments}")
    endif()
    math(EXPR count "${count}+1")
endforeach()
message(STATUS "Rejected ${count} invalid viewer command combinations before Vulkan startup")
