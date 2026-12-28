#pragma once
#include "utf8.hpp"

namespace tui {
inline int columns(char32_t c) {
    if (c >= 0x4e00 && c <= 0x9fff)
        return 2;
    if (c >= 0xff01 && c <= 0xff60)
        return 2;
    if (c >= 0x1f300 && c <= 0x1faff)
        return 2;
    return 1;
}

inline std::size_t simple_width(std::string_view s) {
    std::size_t width = 0;
    while (!s.empty()) {
        auto [value, bytes] = decode(s);
        width += columns(value);
        s.remove_prefix(bytes);
    }
    return width;
}
}  // namespace tui
