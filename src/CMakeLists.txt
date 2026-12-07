add_library(winding_vulkan STATIC
    vulkan/context.cpp
    vulkan/device_selection.cpp
)
target_include_directories(winding_vulkan PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(winding_vulkan PUBLIC Vulkan::Vulkan)

add_library(winding_inputs STATIC app/testcase.cpp mesh/mesh.cpp)
target_include_directories(winding_inputs PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(winding_inputs SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party")

add_executable(winding_lab app/main.cpp)
target_link_libraries(winding_lab PRIVATE winding_vulkan winding_inputs)
set_target_properties(winding_lab PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

foreach(target winding_vulkan winding_inputs winding_lab)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
