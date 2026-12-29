#pragma once
#include <charconv>
#include <iostream>
#include <optional>
#include <string_view>

namespace tui {
struct MouseMode {
    MouseMode() { std::cout << "\x1b[?1002h\x1b[?1006h" << std::flush; }
    ~MouseMode() { std::cout << "\x1b[?1006l\x1b[?1002l" << std::flush; }
    MouseMode(const MouseMode&)            = delete;
    MouseMode& operator=(const MouseMode&) = delete;
};

struct Pointer {
    enum Action {
        down,
        move,
        up,
        wheel_up,
        wheel_down
    } action;
    int x, y;
};

inline std::optional<Pointer> pointer(std::string_view s) {
    if (!s.starts_with("\x1b[<"))
        return {};
    s.remove_prefix(3);
    auto field = [&](int& value, char stop) {
        if (s.empty())
            return false;
        auto end     = s.data() + s.size();
        auto [p, ec] = std::from_chars(s.data(), end, value);
        if (ec != std::errc{} || p == end || *p != stop)
            return false;
        s.remove_prefix(p - s.data() + 1);
        return true;
    };
    int button, x, y;
    if (!field(button, ';') || !field(x, ';') || s.empty())
        return {};
    char last = s.back();
    if (!field(y, last) || !s.empty() || x <= 0 || y <= 0)
        return {};
    --x;
    --y;
    if (button == 0 && last == 'm')
        return Pointer{Pointer::up, x, y};
    if (last != 'M')
        return {};
    if (button == 0)
        return Pointer{Pointer::down, x, y};
    if (button == 32)
        return Pointer{Pointer::move, x, y};
    if (button == 64)
        return Pointer{Pointer::wheel_up, x, y};
    if (button == 65)
        return Pointer{Pointer::wheel_down, x, y};
    return {};
}
}  // namespace tui
