cmake_minimum_required(VERSION 3.16)
project(14_static_destroy_order CXX)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- 复现代码:同一组源文件,两种链接顺序 ---
# order_a:buffer.cpp 在前,g_writer 先析构,那时 g_buf 还活着,不崩
# order_b:writer.cpp 在前,g_buf 先析构,g_writer 析构时写已释放的堆
# 要看到 ASAN 报告得手动加 -fsanitize=address,见文件末尾
add_executable(order_a buffer.cpp writer.cpp main.cpp)
add_executable(order_b writer.cpp buffer.cpp main.cpp)
foreach(t order_a order_b)
    target_compile_options(${t} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /Od /Z7>
                                         $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O0>)
endforeach()

# --- 修复代码:被依赖的一方改成函数内静态局部变量 ---
add_executable(fixed fixed.cpp)
target_compile_options(fixed PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /Od /Z7>
                                     $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O0>)

# --- ASAN 选项（可选，手动开启） ---
# --- 修法一(错):静态局部变量,ASAN 照样报,留给读者复现 ---
add_executable(fixed_static_local fixed_static_local.cpp)
# --- 修法三:收尾在 main 里显式调 ---
add_executable(fixed_flush fixed_flush.cpp)
foreach(t fixed_static_local fixed_flush)
    target_compile_options(${t} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /Od /Z7>
                                         $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -g -O0>)
endforeach()

# --- ASAN 选项（可选，手动开启） ---
# cmake -DCMAKE_CXX_FLAGS="-fsanitize=address -g" ..
# MSVC: cmake -DCMAKE_CXX_FLAGS="/fsanitize=address /Z7" ..
