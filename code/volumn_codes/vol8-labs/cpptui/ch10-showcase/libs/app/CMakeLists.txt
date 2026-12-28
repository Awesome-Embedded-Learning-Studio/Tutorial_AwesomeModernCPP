add_library(cpptui_app STATIC src/app.cpp)
target_include_directories(cpptui_app PUBLIC include)
target_link_libraries(cpptui_app PUBLIC cpptui_terminal PRIVATE cpptui_warnings)
