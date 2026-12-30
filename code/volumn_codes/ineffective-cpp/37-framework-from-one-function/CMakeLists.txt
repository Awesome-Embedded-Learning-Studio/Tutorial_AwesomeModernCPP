cmake_minimum_required(VERSION 3.16)
project(37_framework_from_one_function CXX)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(framework framework/main.cpp)
target_compile_options(framework PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                         $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)

add_executable(function function/main.cpp)
target_compile_options(function PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
