cmake_minimum_required(VERSION 3.16)
project(47_header_library_grows CXX)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

foreach(v v1 v2 v3 v1heavy v3heavy)
  add_executable(${v} ${v}/user.cpp)
  target_compile_options(${v} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                      $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
endforeach()
