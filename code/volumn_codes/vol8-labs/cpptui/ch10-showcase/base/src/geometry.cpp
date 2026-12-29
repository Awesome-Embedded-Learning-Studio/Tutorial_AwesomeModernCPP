#include "cpptui/geometry.hpp"

#include <algorithm>

namespace cpptui {

bool Rect::empty() const {
    return width <= 0 || height <= 0;
}

bool Rect::contains(Point point) const {
    const auto kColumn = static_cast<long long>(point.column) - left;
    const auto kRow    = static_cast<long long>(point.row) - top;
    return kColumn >= 0 && kColumn < width && kRow >= 0 && kRow < height;
}

Rect Rect::inset(int horizontal, int vertical) const {
    if (empty() || horizontal > width / 2 || vertical > height / 2) {
        return {};
    }
    const int kAcross = std::max(0, horizontal);
    const int kDown   = std::max(0, vertical);
    return {
        .left   = left + kAcross,
        .top    = top + kDown,
        .width  = width - (2 * kAcross),
        .height = height - (2 * kDown),
    };
}

}  // namespace cpptui
