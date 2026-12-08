# The open octant triangle has winding 1/8 at the origin. Its +X closing
# cone is singular, so this off-surface query exposes the base correction gap.
file(MAKE_DIRECTORY "${TEST_ROOT}")
file(WRITE "${TEST_ROOT}/mesh.obj" "v 1 0 0\nv 0 1 0\nv 0 0 1\nf 1 2 3\n")
file(WRITE "${TEST_ROOT}/case.json" [=[{
  "schema_version":1,"id":"base-correction-view","status":"ready","purpose":"Uncorrected/corrected comparison regression",
  "comparison":["paper_robust","ray_retry"],"mesh":"mesh.obj",
  "slice":{"origin":[0,0,0],"axis_u":[1,0,0],"axis_v":[0,1,0],"extent":[2,2],"resolution":[1,1]},
  "ray_direction":[1,0,0],
  "retry":{"barycentric_epsilon":0.00001,"max_retries":2,
    "directions":[[0.40824829,0.577350269,0.707106781],[0.620173673,0.277350098,0.733799386]],"fallback":"brute_force"},
  "evaluation":{"reference_precision":"float64","surface_exclusion_distance":0.001,"classification_threshold":0.5,"expected_samples":null}
}]=])
file(SHA256 "${TEST_ROOT}/case.json" before)
foreach(pair IN ITEMS "paper_base;paper_robust" "paper_base;ray_retry" "paper_robust;paper_base")
    list(GET pair 0 first)
    list(GET pair 1 second)
    set(name "${first}-${second}")
    set(path "${TEST_ROOT}/${name}.csv")
    execute_process(COMMAND "${WINDING_LAB}" --viewer --case "${TEST_ROOT}/case.json" --resolution 1 1
        --methods "${first}" "${second}" --hidden --frames 2 --validation --output "${path}"
        --capture "${TEST_ROOT}/${name}.ppm"
        RESULT_VARIABLE code OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 90)
    file(WRITE "${TEST_ROOT}/${name}.log" "${output}\n${errors}")
    if(NOT code EQUAL 0 OR NOT output MATCHES "Validation errors: 0, warnings: 0")
        message(FATAL_ERROR "Base comparison failed: ${name}\n${output}\n${errors}")
    endif()
    file(STRINGS "${path}" rows)
    list(LENGTH rows count)
    if(NOT count EQUAL 2)
        message(FATAL_ERROR "Expected a single query in ${name}")
    endif()
    list(GET rows 0 header)
    if(NOT header MATCHES "${first}_w,${second}_w,abs_difference,${first}_flags,${second}_flags")
        message(FATAL_ERROR "Override did not select/reorder numerical columns")
    endif()
    list(GET rows 1 row)
    string(REPLACE "," ";" fields "${row}")
    if(first STREQUAL "paper_base")
        list(GET fields 4 invalid)
        list(GET fields 5 corrected)
        list(GET fields 7 base_flags)
    else()
        list(GET fields 5 invalid)
        list(GET fields 4 corrected)
        list(GET fields 8 base_flags)
    endif()
    list(GET fields 6 difference)
    math(EXPR singular "${base_flags}&4")
    if(NOT invalid MATCHES "[Nn][Aa][Nn]" OR NOT difference MATCHES "[Nn][Aa][Nn]" OR NOT singular)
        message(FATAL_ERROR "Base singularity or invalid difference was concealed: ${row}")
    endif()
    if(corrected LESS 0.124999 OR corrected GREATER 0.125001)
        message(FATAL_ERROR "Corrected value is not 1/8: ${row}")
    endif()
endforeach()
file(SHA256 "${TEST_ROOT}/case.json" after)
if(NOT before STREQUAL after)
    message(FATAL_ERROR "Viewer method override changed the manifest")
endif()
message(STATUS "BASE versus ROBUST/RETRY and reversed order preserve the invalid base value/difference; corrected value is 1/8")
