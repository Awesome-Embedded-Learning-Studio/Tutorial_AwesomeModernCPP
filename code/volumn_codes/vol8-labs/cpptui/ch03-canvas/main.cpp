#include <iostream>

#include "wave.hpp"

int main() {
    tui::Canvas c(48, 13);
    c.put(0, 0, status(3, 4));
    for (int i = 0; i < 4; ++i) {
        int y = 1 + 3 * i;
        c.put(0, y, tui::names[i]);
        if (i == 1)
            c.put(14, y, "通道已关闭");
        else
            tui::wave(c, 14, y, i, 36);
    }
    std::cout << c.plain();
}
