add_library(greet greet.cpp)

target_include_directories(greet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
