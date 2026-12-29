#include "terminal/keys.hpp"

#include <iostream>

int main() {
    int a = tui::select(0, tui::from_sequence("\x1b[B"));
    int b = tui::select(0, tui::from_virtual_key(0x28, true));
    b     = tui::select(b, tui::from_virtual_key(0x28, false));
    if (a != 1 || b != a)
        return 1;
    if (tui::select(0, tui::from_sequence("\x1b[A")) != 3)
        return 1;
    if (tui::select(0, tui::from_virtual_key(0x26, true)) != 3)
        return 1;
    std::cout << "CSI B and VK_DOWN: row " << a << '\n';
}
