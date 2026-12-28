#include <iostream>

#include "ui/icon.hpp"

int main() {
    tui::Canvas c(19, 3);
    tui::icon(c, 0, 0, 36);
    tui::icon(c, 11, 0, 0);
    std::cout << c.plain();
    std::cout << "\x1b[32;41m▀\x1b[0m\n";
}
