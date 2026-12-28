cmake_minimum_required(VERSION 3.20)
project(CppTui VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(CTest)

add_library(cpptui_warnings INTERFACE)
if(MSVC)
    target_compile_options(cpptui_warnings INTERFACE /W4 /permissive- /utf-8)
else()
    target_compile_options(cpptui_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

add_subdirectory(base)
add_subdirectory(libs/terminal)
add_subdirectory(libs/app)
add_subdirectory(libs/ui)
add_subdirectory(libs/plot)
add_subdirectory(user/counter)
add_subdirectory(user/scope)
add_subdirectory(user/monitor)
add_subdirectory(user/board)
add_custom_target(run COMMAND tinyscope DEPENDS tinyscope USES_TERMINAL)
if(BUILD_TESTING)
    add_subdirectory(test)
    add_custom_target(check
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure $<$<BOOL:$<CONFIG>>:-C> $<CONFIG>
        DEPENDS tinycounter tinyscope tinymonitor tinyboard
                text_test canvas_test scope_test desktop_test controls_test graphics_test text_field_test
                cpptui_plot_test cpptui_decoder_test cpptui_monitor_test chart_test board_test
        USES_TERMINAL)
    if(TARGET cpptui_terminal_test)
        add_dependencies(check cpptui_terminal_test)
    endif()
endif()
