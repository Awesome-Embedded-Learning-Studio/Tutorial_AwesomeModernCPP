#include <iostream>

#include "plot/dots.hpp"

int main() {
    tui::Canvas c(1, 1);
    tui::Dots   dots(c, 0, 0, 1, 1);
    for (int y = 0; y < 4; ++y)
        dots.point(0, y);
    std::cout << c.plain();
    for (int y = 0; y < 4; ++y)
        dots.point(1, y);
    dots.point(1, 3);
    std::cout << c.plain();
    return c.plain() == "⣿\n" ? 0 : 1;
}
