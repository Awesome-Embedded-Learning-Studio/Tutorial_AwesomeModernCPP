cmake_minimum_required(VERSION 3.20)
project(mock_isolation CXX)
enable_testing()
set(CMAKE_CXX_STANDARD 20)
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(googletest)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)

add_library(report report.cpp)
target_include_directories(report PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(gmock_tests gmock_tests.cpp)
target_link_libraries(gmock_tests PRIVATE report GTest::gmock_main)

add_executable(catch2_tests catch2_tests.cpp)
target_link_libraries(catch2_tests PRIVATE report Catch2::Catch2WithMain)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
include(GoogleTest)
gtest_discover_tests(gmock_tests)
catch_discover_tests(catch2_tests)
