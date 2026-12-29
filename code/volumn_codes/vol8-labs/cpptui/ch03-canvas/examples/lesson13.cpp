#include <iostream>

#include "full_frame.hpp"

int main() {
    tui::Canvas c(4, 1);
    c.put(0, 0, "时钟", 36);
    auto first  = tui::draw(c);
    auto second = tui::draw(c);
    std::cout << first << second << '\n';
    std::cout << first.size() << ' ' << second.size() << '\n';
}
