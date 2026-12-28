#pragma once
#include <array>

#include "../base/canvas.hpp"

namespace tui {
inline void icon(Canvas& c, int x, int y, int ink) {
    constexpr std::array<unsigned, 6> rows{0x24, 0x7e, 0xff, 0xdb, 0x7e, 0x24};
    constexpr std::string_view        blocks[] = {" ", "▀", "▄", "█"};
    for (int pair = 0; pair < 3; ++pair) {
        for (int col = 0; col < 8; ++col) {
            auto mask   = 0x80U >> col;
            int  top    = (rows[2 * pair] & mask) != 0;
            int  bottom = (rows[2 * pair + 1] & mask) != 0;
            c.put(x + col, y + pair, blocks[top + 2 * bottom], ink);
        }
    }
}
}  // namespace tui
