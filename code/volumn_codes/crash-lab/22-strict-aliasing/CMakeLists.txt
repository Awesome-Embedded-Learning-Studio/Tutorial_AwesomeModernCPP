cmake_minimum_required(VERSION 3.16)
project(11_strict_aliasing CXX)

# MSVC:按 UTF-8 读源码与执行字符集(源文件是 UTF-8 无 BOM,含中文注释/字符串,
# 不显式声明会被 cl 按系统代码页误读,C2001 常量中有换行符)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- 复现代码:同一份源码编三份,只有优化选项不同 ---
# /Z7 保留调试信息并避免 sccache 编译时共享 PDB。
add_executable(crash crash.cpp)
target_compile_options(crash PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /Od /Z7>
                                     $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O0>)
add_executable(crash_o2 crash.cpp)
target_compile_options(crash_o2 PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                       $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O2>)
add_executable(crash_o2_noalias crash.cpp)
target_compile_options(crash_o2_noalias PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                                 $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O2 -fno-strict-aliasing>)

# --- 修复代码 ---
add_executable(fixed fixed.cpp)
target_compile_options(fixed PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /Od /Z7>
                                     $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O0>)
