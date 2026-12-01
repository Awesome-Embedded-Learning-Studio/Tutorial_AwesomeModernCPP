cmake_minimum_required(VERSION 3.20)
project(doctest_demo CXX)
enable_testing()
set(CMAKE_CXX_STANDARD 20)
include(FetchContent)
FetchContent_Declare(
    doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.5.3
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(doctest)
add_library(calc add.cpp)
target_include_directories(calc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
add_executable(test_add test_add.cpp)
target_link_libraries(test_add PRIVATE calc doctest::doctest)
list(APPEND CMAKE_MODULE_PATH ${doctest_SOURCE_DIR}/scripts/cmake)
include(doctest)
doctest_discover_tests(test_add)
