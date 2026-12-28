#include <iostream>

#include "base/canvas.hpp"

int main() {
    tui::Canvas c(4, 1);
    c.put(0, 0, "时钟");
    std::cout << c.plain();
    c.put(1, 0, "A");
    std::cout << c.plain();
    return c.plain() == " A钟\n" ? 0 : 1;
}
