#pragma once
#include <array>

#include "base/canvas.hpp"
#include "base/status.hpp"

namespace tui {
inline constexpr std::array<std::string_view, 4> names{"SCK 时钟", "MOSI 发送", "MISO 接收",
                                                       "CS 片选"};

inline void wave(Canvas& c, int left, int row, int channel, int ink) {
    constexpr std::array<unsigned, 4> data{0, 0xb2, 0x69, 0};
    const int                         span = c.cols() - left;
    if (span < 16)
        return;
    bool last = channel == 3;
    for (int x = 0; x < span; ++x) {
        int  half = x * 16 / span;
        bool high = channel == 0 ? half % 2 != 0 : (data.at(channel) >> (7 - half / 2)) & 1U;
        if (high == last) {
            c.put(left + x, row + (high ? 0 : 1), "─", ink);
        } else {
            c.put(left + x, row, high ? "┌" : "┐", ink);
            c.put(left + x, row + 1, high ? "┘" : "└", ink);
        }
        last = high;
    }
}
}  // namespace tui
