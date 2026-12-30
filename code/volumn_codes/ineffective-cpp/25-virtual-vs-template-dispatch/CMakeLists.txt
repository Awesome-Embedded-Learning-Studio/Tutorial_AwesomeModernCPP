cmake_minimum_required(VERSION 3.16)
project(25_virtual_vs_template_dispatch CXX)

# MSVC:按 UTF-8 读源码与执行字符集(源文件是 UTF-8 无 BOM,含中文注释/字符串,
# 不显式声明会被 cl 按系统代码页误读,C2001 常量中有换行符)
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 虚函数版
add_executable(ineffective ineffective.cpp)

# 模板加 switch 版
add_executable(fixed fixed.cpp)

foreach(target IN ITEMS ineffective fixed)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /O2 /Z7)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -O2)
    endif()
endforeach()
