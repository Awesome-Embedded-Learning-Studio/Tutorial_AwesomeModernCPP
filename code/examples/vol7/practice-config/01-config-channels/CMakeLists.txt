cmake_minimum_required(VERSION 3.20)
project(greet LANGUAGES CXX)

add_executable(greet main.cpp)
target_compile_features(greet PRIVATE cxx_std_20)
