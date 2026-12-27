#include <iostream>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"

int main() {
    constexpr cpptui::Point kRightHalf{.column = 1, .row = 0};
    cpptui::Canvas          line({.columns = 4, .rows = 1});
    line.write({}, "时钟", {});
    std::cout << "覆盖前：" << line.plain_text();
    std::cout << "“时”的右半格标记：" << line.at(kRightHalf).columns << '\n';

    line.write(kRightHalf, "A", {});
    std::cout << "覆盖后：" << line.plain_text();
}
