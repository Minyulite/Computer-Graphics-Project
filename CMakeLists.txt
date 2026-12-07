cmake_minimum_required(VERSION 3.24)

project(WindingNumberVulkan VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use a 64-bit C++ toolchain for the Vulkan project.")
endif()

find_package(Vulkan 1.3 REQUIRED COMPONENTS glslc)

include(CTest)
add_subdirectory(src)
add_subdirectory(shaders)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
