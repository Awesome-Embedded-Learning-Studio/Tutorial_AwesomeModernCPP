#include <iostream>

#include "cpptui/canvas.hpp"
#include "cpptui/icon.hpp"
#include "cpptui/theme.hpp"

int main() {
    using namespace cpptui;
    constexpr Icon  kChip({
        0b00101000,
        0b01111110,
        0b11000011,
        0b01011010,
        0b11011011,
        0b01000010,
        0b01111110,
        0b00010100,
    });
    constexpr Style kLabel{.foreground = kLagoon.text, .background = kLagoon.paper};
    constexpr Style kInk{.foreground = kLagoon.accent(), .background = kLagoon.paper};
    Canvas          panel({.columns = 20, .rows = Icon::kHeight}, kLabel);
    panel.write({.row = 1}, "芯片", kLabel);
    kChip.draw(panel, {.column = 5}, kInk);
    panel.write({.column = 14, .row = 1}, "采样中", kLabel);
    std::cout << panel.plain_text();
}
