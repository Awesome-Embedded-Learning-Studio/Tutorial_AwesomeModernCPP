add_library(scope_view STATIC scope.cpp waveform.cpp)
target_include_directories(scope_view PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(scope_view PUBLIC cpptui_ui PRIVATE cpptui_warnings)

add_executable(tinyscope main.cpp)
target_link_libraries(tinyscope PRIVATE scope_view cpptui_app cpptui_warnings)
set_target_properties(tinyscope PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
