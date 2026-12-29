#include <iostream>

#include "base/paint.hpp"

int main() {
    tui::Canvas   c(4, 1);
    tui::Renderer renderer;
    c.put(0, 0, "时钟", 36);
    auto first  = renderer.draw(c);
    auto second = renderer.draw(c);
    c.put(0, 0, "闹", 36);
    auto third = renderer.draw(c);
    std::cout << first.size() << ' ' << second.size() << ' ' << third.size() << '\n';
    return second.empty() && !third.empty() ? 0 : 1;
}
