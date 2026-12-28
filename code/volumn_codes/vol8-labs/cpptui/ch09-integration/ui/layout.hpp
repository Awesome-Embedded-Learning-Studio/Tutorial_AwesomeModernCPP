#pragma once
#include "buttons.hpp"

namespace tui {
inline void layout(Row& row, int columns) {
    constexpr int weights[] = {1, 2, 1};
    const int     available = std::max(0, columns - 4);
    int           used = 0, x = 1;
    for (int i = 0; i < 3; ++i) {
        int width               = available * (used + weights[i]) / 4 - available * used / 4;
        row.children.at(i)->box = {x, 3, width, 1};
        used += weights[i];
        x += width + 1;
    }
}
}  // namespace tui
