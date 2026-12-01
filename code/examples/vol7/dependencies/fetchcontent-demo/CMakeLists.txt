cmake_minimum_required(VERSION 3.20)
project(fetch_demo LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
    fmt
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG 12.2.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(fmt)

add_executable(fetch_demo main.cpp)
target_link_libraries(fetch_demo PRIVATE fmt::fmt)
