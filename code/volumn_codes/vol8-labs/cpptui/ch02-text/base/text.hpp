#pragma once
#include <string>

#include "width.hpp"

namespace tui {
struct Glyph {
    std::string text;
    int         width;
};

inline bool accent(char32_t c) {
    return c >= 0x0300 && c <= 0x036f;
}

inline Glyph next_glyph(std::string_view& s) {
    if (s.empty())
        return {"", 0};
    auto [c, n] = decode(s);
    auto part   = s.substr(0, n);
    s.remove_prefix(n);
    if (c < 32 || (c >= 0x7f && c <= 0x9f) || c == 0xfffd || accent(c)) {
        return {"\ufffd", 1};
    }
    Glyph g{std::string(part), columns(c)};
    while (!s.empty()) {
        auto mark = decode(s);
        if (!accent(mark.value))
            break;
        g.text.append(s.substr(0, mark.bytes));
        s.remove_prefix(mark.bytes);
    }
    return g;
}

inline std::size_t width(std::string_view s) {
    std::size_t sum = 0;
    while (!s.empty())
        sum += next_glyph(s).width;
    return sum;
}
}  // namespace tui
