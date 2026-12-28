#pragma once
#include <string_view>

namespace tui {
enum class Arrow {
    up,
    down,
    other
};

inline Arrow from_sequence(std::string_view s) {
    if (s == "\x1b[A")
        return Arrow::up;
    if (s == "\x1b[B")
        return Arrow::down;
    return Arrow::other;
}

inline Arrow from_virtual_key(unsigned key, bool pressed) {
    if (!pressed)
        return Arrow::other;
    if (key == 0x26)
        return Arrow::up;
    if (key == 0x28)
        return Arrow::down;
    return Arrow::other;
}

inline int select(int row, Arrow key) {
    if (key == Arrow::up)
        return (row + 3) % 4;
    if (key == Arrow::down)
        return (row + 1) % 4;
    return row;
}
}  // namespace tui
