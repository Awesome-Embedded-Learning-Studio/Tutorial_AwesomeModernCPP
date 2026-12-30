cmake_minimum_required(VERSION 3.16)
project(13_static_init_order CXX)

# MSVC:按 UTF-8 读源码与执行字符集(源文件是 UTF-8 无 BOM,含中文注释/字符串,
# 不显式声明会被 cl 按系统代码页误读,C2001 常量中有换行符)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- 复现代码:同一组源文件,两种链接顺序 ---
# order_a:first_user.cpp 在前,它的动态初始化先跑,g_table 还没构造,崩
# order_b:table.cpp 在前,g_table 先构造,活
# 顺序由 CMake 的链接命令决定,各生成器可能不同,复现以手动链接命令为准
add_executable(order_a first_user.cpp table.cpp)
add_executable(order_b table.cpp first_user.cpp)
foreach(t order_a order_b)
    target_compile_options(${t} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /Od /Z7>
                                         $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O0>)
endforeach()

# --- 修复代码:函数内静态局部变量,按需构造 ---
add_executable(fixed fixed.cpp)
target_compile_options(fixed PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /Od /Z7>
                                     $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O0>)

# --- 对照组:被依赖的是 int,两种链接顺序都活 ---
add_executable(int_a int_control_a.cpp int_control_b.cpp)
add_executable(int_b int_control_b.cpp int_control_a.cpp)
foreach(t int_a int_b)
    target_compile_options(${t} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /Od /Z7>
                                         $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O0>)
endforeach()

# --- ASAN 选项（可选，手动开启） ---
# cmake -DCMAKE_CXX_FLAGS="-fsanitize=address -g" ..
# MSVC: cmake -DCMAKE_CXX_FLAGS="/fsanitize=address /Z7" ..
