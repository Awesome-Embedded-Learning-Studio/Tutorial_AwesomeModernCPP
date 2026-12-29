add_executable(text_test text.cpp)
target_link_libraries(text_test PRIVATE cpptui_base cpptui_warnings)
add_test(NAME text.glyphs COMMAND text_test)

add_executable(canvas_test canvas.cpp)
target_link_libraries(canvas_test PRIVATE cpptui_ui cpptui_warnings)
add_test(NAME canvas.rendering COMMAND canvas_test)

add_executable(scope_test scope.cpp)
target_link_libraries(scope_test PRIVATE scope_view cpptui_warnings)
add_test(NAME scope.interaction COMMAND scope_test)

add_test(NAME scope.plain COMMAND tinyscope --plain)
set_tests_properties(scope.plain PROPERTIES PASS_REGULAR_EXPRESSION "MOSI 发送")

foreach(suite IN ITEMS desktop controls graphics text_field)
    add_executable(${suite}_test ${suite}.cpp)
    target_link_libraries(${suite}_test PRIVATE cpptui_ui cpptui_warnings)
    add_test(NAME ui.${suite} COMMAND ${suite}_test)
endforeach()
