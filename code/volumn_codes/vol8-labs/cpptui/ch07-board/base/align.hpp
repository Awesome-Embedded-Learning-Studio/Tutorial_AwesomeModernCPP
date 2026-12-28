#pragma once
#include "text.hpp"

namespace tui {
inline std::string field(std::string_view text, std::size_t space, bool right) {
    auto        used = width(text);
    std::string pad(space > used ? space - used : 0, ' ');
    return right ? pad + std::string(text) : std::string(text) + pad;
}
}  // namespace tui
