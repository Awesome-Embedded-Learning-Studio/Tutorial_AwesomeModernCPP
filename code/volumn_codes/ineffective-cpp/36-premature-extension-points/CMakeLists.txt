cmake_minimum_required(VERSION 3.16)
project(36_premature_extension_points CXX)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(extension extension/main.cpp)
target_compile_options(extension PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                         $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)

add_executable(minimal minimal/main.cpp)
target_compile_options(minimal PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                        $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
