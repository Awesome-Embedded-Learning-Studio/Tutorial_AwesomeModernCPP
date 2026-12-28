cmake_minimum_required(VERSION 3.22)

include(cmake/compiler.cmake)
project(cppos LANGUAGES CXX ASM)
cppos_check_compilers()

add_library(common INTERFACE)
target_include_directories(common INTERFACE "${PROJECT_SOURCE_DIR}")
target_compile_options(common INTERFACE -Wall -Wextra -Werror -g)

set(PORTABLE_SOURCES
    kernel/memory/pages.cpp
    kernel/memory/space.cpp
    kernel/process/elf.cpp
    kernel/process/load.cpp
    kernel/process/process.cpp
    kernel/fs/ramfs.cpp)
include(cmake/rv64.cmake)
cppos_image(kernel)
include(cmake/qemu.cmake)

include(CTest)
if(BUILD_TESTING)
    cppos_image(kernel_ubsan -fsanitize=undefined -fsanitize-trap=all)
    add_subdirectory(test)
endif()
