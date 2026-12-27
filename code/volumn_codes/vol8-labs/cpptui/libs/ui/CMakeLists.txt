add_library(cpptui_ui STATIC
    src/splitter.cpp src/icon.cpp src/painter.cpp src/graphics.cpp
    src/widget.cpp src/box.cpp src/controls.cpp src/table.cpp src/text_field.cpp
    src/window.cpp src/desktop.cpp)
target_include_directories(cpptui_ui PUBLIC include)
target_link_libraries(cpptui_ui PUBLIC cpptui_base PRIVATE cpptui_warnings)
