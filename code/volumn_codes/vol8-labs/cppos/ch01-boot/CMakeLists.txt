cmake_minimum_required(VERSION 3.22)
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiler.cmake")
project(cppos LANGUAGES CXX ASM)

include(cmake/rv64.cmake)
cppos_image(kernel)
include(cmake/qemu.cmake)

include(CTest)
if(BUILD_TESTING)
    cppos_image(kernel_ubsan -fsanitize=undefined -fsanitize-trap=all)
    add_subdirectory(test)
endif()
