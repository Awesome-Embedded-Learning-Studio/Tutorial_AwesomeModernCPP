cmake_minimum_required(VERSION 3.16)
project(33_interface_single_impl CXX)

add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_subdirectory(isolated)
# 分层版：接口、实现和两层转发，连同主程序共 4 个头文件和 2 个源文件
add_executable(layered layered/main.cpp layered/disk_storage.cpp)
target_compile_options(layered PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                         $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)

# 直接版:一个头
add_executable(direct direct/main.cpp)
target_compile_options(direct PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                       $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)

# 测试:分层版换 mock，直接版测真的
add_executable(test_layered test/test_layered.cpp)
target_compile_options(test_layered PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                              $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
add_executable(test_direct test/test_direct.cpp)
target_compile_options(test_direct PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2 /Z7>
                                             $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -O2>)
