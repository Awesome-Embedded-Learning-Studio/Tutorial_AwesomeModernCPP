#pragma once

#include <array>
#include <cstdint>
#include <limits>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"

namespace cpptui {

/// Eight monochrome rows, most significant bit on the left. No icon font required.
class Icon {
public:
    static constexpr int kSide        = std::numeric_limits<std::uint8_t>::digits;
    static constexpr int kRowsPerCell = 2;
    static constexpr int kHeight      = kSide / kRowsPerCell;
    using Pixels                      = std::array<std::uint8_t, kSide>;

    constexpr explicit Icon(Pixels pixels) : pixels_(pixels) {}
    void draw(Canvas& canvas, Point origin, Style ink) const;

private:
    Pixels pixels_;
};

}  // namespace cpptui
