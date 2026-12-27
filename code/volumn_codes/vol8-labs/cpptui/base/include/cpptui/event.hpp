#pragma once

#include <cstdint>
#include <string>
#include <variant>

#include "cpptui/geometry.hpp"

namespace cpptui {

enum class Key : std::uint8_t {
    kQuit,
    kUp,
    kDown,
    kLeft,
    kRight,
    kToggle,
    kTheme,
    kCancel,
    kTab,
    kBackTab,
    kHome,
    kEnd,
    kBackspace,
    kDelete,
    kPageUp,
    kPageDown,
};

enum class PointerAction : std::uint8_t {
    kPress,
    kMove,
    kRelease,
    kScrollUp,
    kScrollDown,
    kHover,
};

struct Pointer {
    PointerAction action{};
    Point         position;
};

struct Resize {
    Size size;
};

/// Printable input is not a shortcut until a view decides to interpret it as one.
struct TextInput {
    std::string text;
};

struct Tick {};

using Event = std::variant<Key, Pointer, Resize, TextInput, Tick>;

}  // namespace cpptui
