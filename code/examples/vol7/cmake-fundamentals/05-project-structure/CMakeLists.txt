cmake_minimum_required(VERSION 3.20)
project(greet_proj LANGUAGES CXX)

add_subdirectory(src)
add_subdirectory(app)

include(CTest)
add_subdirectory(tests)
