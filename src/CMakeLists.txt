add_library(winding_vulkan STATIC
    vulkan/context.cpp
    vulkan/device_selection.cpp
)
target_include_directories(winding_vulkan PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(winding_vulkan PUBLIC Vulkan::Vulkan)

add_executable(winding_lab app/main.cpp)
target_link_libraries(winding_lab PRIVATE winding_vulkan)
set_target_properties(winding_lab PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

foreach(target winding_vulkan winding_lab)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()
