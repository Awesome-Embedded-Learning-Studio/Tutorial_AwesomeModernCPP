cmake_minimum_required(VERSION 3.20)
project(MyTui LANGUAGES CXX)
add_executable(tui main.cpp)
target_compile_features(tui PRIVATE cxx_std_23)
enable_testing()
add_test(NAME status.line COMMAND tui)
set_tests_properties(status.line PROPERTIES PASS_REGULAR_EXPRESSION "通道  3/4")

set(examples lesson01 lesson03 lesson04 lesson05)
foreach(example IN LISTS examples)
    add_executable(${example} EXCLUDE_FROM_ALL examples/${example}.cpp)
    target_compile_features(${example} PRIVATE cxx_std_23)
endforeach()

add_custom_target(run COMMAND tui DEPENDS tui USES_TERMINAL)
add_custom_target(check COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure $<$<BOOL:$<CONFIG>>:-C> $<CONFIG>
                  DEPENDS ${examples} tui USES_TERMINAL)
