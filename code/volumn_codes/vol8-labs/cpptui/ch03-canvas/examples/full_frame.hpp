#pragma once
#include <format>

#include "base/canvas.hpp"

namespace tui {
inline std::string draw(const Canvas& now) {
    std::string out = "\x1b[2J";
    for (int y = 0; y < now.rows(); ++y) {
        for (int x = 0; x < now.cols(); ++x) {
            const auto& cell = now.at(x, y);
            if (cell.width == 0)
                continue;
            out += std::format("\x1b[{};{}H\x1b[{}m", y + 1, x + 1, cell.ink);
            out += cell.text;
        }
    }
    return out + "\x1b[0m";
}
}  // namespace tui
