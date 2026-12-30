cmake_minimum_required(VERSION 3.16)
project(42_header_change_rebuilds_world CXX)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB FAT_SRCS fat/*.cpp)
file(GLOB THIN_SRCS thin/*.cpp)
add_executable(fat ${FAT_SRCS})
target_compile_options(fat PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                   $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
add_executable(thin ${THIN_SRCS})
target_compile_options(thin PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                     $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
