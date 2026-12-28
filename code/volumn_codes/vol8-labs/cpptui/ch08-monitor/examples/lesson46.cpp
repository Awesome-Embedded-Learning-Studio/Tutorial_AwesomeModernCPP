#include <iostream>

#include "plot/line.hpp"

int main() {
    tui::Canvas c(17, 4);
    tui::Dots   dots(c, 0, 0, 17, 4);
    int         samples[] = {1, 8, 5, -1, 7, 9, 2};
    tui::line(dots, samples, 10);
    std::cout << c.plain();
    for (int y = 0; y < 4; ++y)
        if (c.at(8, y).text != " ")
            return 1;
}
