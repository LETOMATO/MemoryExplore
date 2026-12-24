cmake_minimum_required(VERSION 3.20)
project(memory_explore VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if(APPLE)
    set(SYSTEM_INFO_PLATFORM_SOURCE src/platform/macos/system_info_macos.c)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(SYSTEM_INFO_PLATFORM_SOURCE src/platform/linux/system_info_linux.c)
else()
    message(FATAL_ERROR "memory-explore currently supports only macOS and Linux")
endif()

set(MEMORY_EXPLORE_COMMON_SOURCES
    src/common/cli.c
    src/common/timer.c
    src/common/system_info.c
)

set(MEMORY_EXPLORE_EXPERIMENT_SOURCES
    src/experiments/basic/stride.c
    src/experiments/basic/matrix_traversal.c
    src/experiments/basic/pointer_chase.c
    src/experiments/bandwidth/read_write.c
)

add_executable(memory-explore
    src/main.c
    ${MEMORY_EXPLORE_COMMON_SOURCES}
    ${SYSTEM_INFO_PLATFORM_SOURCE}
    ${MEMORY_EXPLORE_EXPERIMENT_SOURCES}
)
target_include_directories(memory-explore PRIVATE include)
target_compile_options(memory-explore PRIVATE -O2 -Wall -Wextra -Wpedantic)
