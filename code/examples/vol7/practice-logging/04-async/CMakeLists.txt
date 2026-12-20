cmake_minimum_required(VERSION 3.20)
project(greet LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
    yaml-cpp
    GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
    GIT_TAG yaml-cpp-0.9.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(yaml-cpp)

FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.17.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(spdlog)

add_executable(greet main.cpp)
target_compile_features(greet PRIVATE cxx_std_20)
target_link_libraries(greet PRIVATE yaml-cpp::yaml-cpp spdlog::spdlog)
