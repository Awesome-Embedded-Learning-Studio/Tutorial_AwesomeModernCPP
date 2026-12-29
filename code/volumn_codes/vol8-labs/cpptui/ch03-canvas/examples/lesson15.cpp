#include <iostream>

#include "base/paint.hpp"

int main() {
    tui::Canvas   c(4, 1);
    tui::Renderer renderer;
    c.put(0, 0, "时钟", 36);
    renderer.draw(c);
    c.put(0, 0, "时", 33);
    auto tint = renderer.draw(c);
    c.put(0, 0, "A");
    auto narrow = renderer.draw(c);
    auto resize = renderer.draw(tui::Canvas(3, 1));
    if (!tint.contains("\x1b[33m") || !narrow.contains("\x1b[1;2H\x1b[0m "))
        return 1;
    if (c.plain() != "A 钟\n" || !resize.starts_with("\x1b[2J"))
        return 1;
    std::cout << c.plain() << "color, blank, resize ok\n";
}
