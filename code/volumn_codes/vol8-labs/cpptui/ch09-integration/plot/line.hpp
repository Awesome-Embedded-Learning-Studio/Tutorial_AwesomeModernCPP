#pragma once
#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

#include "dots.hpp"

namespace tui {
inline void line(Dots& dots, std::span<const int> data, int scale) {
    if (data.empty() || scale <= 0)
        return;
    struct Point {
        int x, y;
    };
    std::optional<Point> last;
    for (std::size_t i = 0; i < data.size(); ++i) {
        if (data[i] < 0) {
            last.reset();
            continue;
        }
        int x = data.size() == 1 ? 0 : int(i * (dots.width() - 1) / (data.size() - 1));
        int y = int((scale - std::min(scale, data[i])) * 1LL * (dots.height() - 1) / scale);
        if (last) {
            int dx = x - last->x, dy = y - last->y;
            int steps = std::max(std::abs(dx), std::abs(dy));
            for (int k = 1; k < steps; ++k) {
                dots.point(last->x + int(std::round(double(dx) * k / steps)),
                           last->y + int(std::round(double(dy) * k / steps)));
            }
        }
        dots.point(x, y);
        last = Point{x, y};
    }
}
}  // namespace tui
