#pragma once

#include <string_view>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"

namespace cpptui {

/// All writes use local coordinates. A widget cannot accidentally draw over its neighbour.
class Painter {
public:
    Painter(Canvas& canvas, Rect bounds);
    [[nodiscard]] int width() const;
    [[nodiscard]] int height() const;
    void              fill(Style style);
    void              line(int row, Style style);
    void              text(int column, int row, std::string_view text, Style style);
    void              centered(int row, std::string_view text, Style style);
    void              border(Style style);

private:
    Canvas& canvas_;
    Rect    bounds_;
};

}  // namespace cpptui
