cmake_minimum_required(VERSION 3.16)
project(40_three_ways_to_report_error CXX)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(three three/callers.cpp)
target_compile_options(three PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                      $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)

add_executable(one one/callers.cpp)
target_compile_options(one PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
