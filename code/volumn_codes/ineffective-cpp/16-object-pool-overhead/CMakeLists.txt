cmake_minimum_required(VERSION 3.16)
project(11_object_pool_overhead CXX)

# MSVC:按 UTF-8 读源码与执行字符集(源文件是 UTF-8 无 BOM,含中文注释/字符串,
# 不显式声明会被 cl 按系统代码页误读,C2001 常量中有换行符)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

find_package(Threads REQUIRED)
link_libraries(Threads::Threads)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- 低效版 ---
add_executable(ineffective ineffective.cpp
    sink.cpp)
target_compile_options(ineffective PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                          $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)

# --- 改好的版本 ---
add_executable(fixed fixed.cpp
    sink.cpp)
target_compile_options(fixed PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                     $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)

# Linux 的 getrusage 以 KiB 报告 ru_maxrss。
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(requests requests.cpp sink.cpp)
    target_compile_options(requests PRIVATE -Wall -Wextra -O2)
endif()
