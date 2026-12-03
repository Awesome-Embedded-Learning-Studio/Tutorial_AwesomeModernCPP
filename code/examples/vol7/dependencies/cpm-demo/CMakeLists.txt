cmake_minimum_required(VERSION 3.20)
project(cpm_demo LANGUAGES CXX)

include(cmake/CPM.cmake)
CPMAddPackage("gh:fmtlib/fmt#12.2.1")

add_executable(cpm_demo main.cpp)
target_link_libraries(cpm_demo PRIVATE fmt::fmt)
