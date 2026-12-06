add_executable(game_save game_save.cpp)
target_link_libraries(game_save PRIVATE nlohmann_json::nlohmann_json)
target_compile_options(game_save PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    "$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall;-Wextra;-Wpedantic>")
