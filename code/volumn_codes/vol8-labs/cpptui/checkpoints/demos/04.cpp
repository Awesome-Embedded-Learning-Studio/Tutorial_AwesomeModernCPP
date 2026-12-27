#include <iostream>

#include "cpptui/canvas.hpp"
#include "cpptui/renderer.hpp"

int main() {
    cpptui::Canvas   line({.columns = 9, .rows = 1});
    cpptui::Renderer renderer;
    line.write({}, "通道  3/4", {});
    std::cout << line.plain_text();
    std::cout << "第一帧：" << renderer.render(line).size() << " 字节\n";
    std::cout << "第二帧：" << renderer.render(line).size() << " 字节\n";

    line.write({.column = 6}, "2", {});
    std::cout << line.plain_text();
    std::cout << "改一格：" << renderer.render(line).size() << " 字节\n";
}
