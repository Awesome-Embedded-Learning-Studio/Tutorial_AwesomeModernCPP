add_executable(tinycounter main.cpp)
target_link_libraries(tinycounter PRIVATE cpptui_ui cpptui_app cpptui_warnings)
set_target_properties(tinycounter PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

if(BUILD_TESTING)
    add_test(NAME counter.plain COMMAND tinycounter --plain)
    set_tests_properties(counter.plain PROPERTIES PASS_REGULAR_EXPRESSION "计数  0")
endif()
