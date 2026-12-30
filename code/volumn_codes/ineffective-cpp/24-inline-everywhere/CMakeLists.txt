cmake_minimum_required(VERSION 3.16)
project(24_inline_everywhere CXX)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 两个版本各编一个可执行文件，编译时间和产物大小在 scripts 里量
file(GLOB INLINE_SRCS inline/*.cpp)
file(GLOB NOINLINE_SRCS noinline/*.cpp)
add_executable(inline_ver ${INLINE_SRCS})
add_executable(noinline_ver ${NOINLINE_SRCS})
target_compile_options(inline_ver PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
target_compile_options(noinline_ver PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
