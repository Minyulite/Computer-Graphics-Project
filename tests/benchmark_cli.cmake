foreach(arguments IN ITEMS "--benchmark" "--benchmark;--resolution;4;4" "--warmup;1" "--iterations;2" "--dispatch-limit;2"
    "--benchmark;--case;${CASE_PATH};--resolution;4;4;--warmup;11"
    "--benchmark;--case;${CASE_PATH};--resolution;4;4;--iterations;0"
    "--benchmark;--case;${CASE_PATH};--resolution;4;4;--dispatch-limit;257"
    "--benchmark;--case;${CASE_PATH};--resolution;4;4;--precision;fp32"
    "--benchmark;--case;${CASE_PATH};--resolution;4;4;--profile;bad.json"
    "--benchmark;--case;${CASE_PATH};--resolution;4;4;--viewer")
    execute_process(COMMAND "${WINDING_LAB}" ${arguments} RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 20)
    if(NOT code EQUAL 1 OR NOT errors MATCHES "Error:" OR output MATCHES "Logical device")
        message(FATAL_ERROR "Invalid benchmark flags reached Vulkan: ${arguments}\n${output}\n${errors}")
    endif()
endforeach()
