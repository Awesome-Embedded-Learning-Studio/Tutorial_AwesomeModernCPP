#pragma once
#include <cstddef>
#include <string_view>

namespace tui {
struct Rune {
    char32_t    value;
    std::size_t bytes;
};

inline Rune decode(std::string_view s) {
    if (s.empty())
        return {0, 0};
    const auto first = static_cast<unsigned char>(s.front());
    if (first < 0x80)
        return {first, 1};
    constexpr Rune bad{0xfffd, 1};
    if (first < 0xc2 || first > 0xf4)
        return bad;
    std::size_t n = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
    if (s.size() < n)
        return bad;
    char32_t value = first & (0x7fU >> n);
    for (std::size_t i = 1; i < n; ++i) {
        const auto b = static_cast<unsigned char>(s[i]);
        if ((b & 0xc0) != 0x80)
            return bad;
        value = (value << 6) | (b & 0x3f);
    }
    if ((n == 3 && value < 0x800) || (n == 4 && value < 0x10000))
        return bad;
    if ((value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff)
        return bad;
    return {value, n};
}
}  // namespace tui
