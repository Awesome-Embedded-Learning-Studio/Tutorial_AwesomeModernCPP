cmake_minimum_required(VERSION 3.20)
enable_testing()
project(gtest_demo CXX)
set(CMAKE_CXX_STANDARD 20)
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(googletest)
add_library(calc add.cpp)
target_include_directories(calc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
add_executable(test_add test_add.cpp)
target_link_libraries(test_add PRIVATE calc GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(test_add)
