cmake_minimum_required(VERSION 3.20)
project(catch2_demo CXX)
enable_testing()
set(CMAKE_CXX_STANDARD 20)
include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)
add_library(calc add.cpp)
target_include_directories(calc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
add_executable(test_add test_add.cpp)
target_link_libraries(test_add PRIVATE calc Catch2::Catch2WithMain)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(test_add)
