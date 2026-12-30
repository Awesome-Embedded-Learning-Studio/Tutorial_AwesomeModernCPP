cmake_minimum_required(VERSION 3.16)
project(26_cache_invalidation_per_layer CXX)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

find_package(Threads REQUIRED)
link_libraries(Threads::Threads)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(ineffective ineffective.cpp)
target_compile_options(ineffective PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                          $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)

add_executable(fixed fixed.cpp)
target_compile_options(fixed PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                     $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
