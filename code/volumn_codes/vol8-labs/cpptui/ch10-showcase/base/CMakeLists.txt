add_library(cpptui_base STATIC src/text.cpp src/canvas.cpp src/geometry.cpp src/renderer.cpp)
target_compile_features(cpptui_base PUBLIC cxx_std_23)
target_include_directories(cpptui_base PUBLIC include)
target_link_libraries(cpptui_base PRIVATE cpptui_warnings)
