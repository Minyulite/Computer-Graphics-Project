cmake_minimum_required(VERSION 3.24)

project(WindingNumberVulkan VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan 1.3 REQUIRED COMPONENTS glslc)

add_subdirectory(src)
add_subdirectory(shaders)

# This scaffold deliberately has no executable or shader compilation targets.
# Add them alongside the implementation; do not download dependencies here.
