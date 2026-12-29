#include "cpptui/icon.hpp"

#include <array>
#include <string_view>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"

namespace cpptui {

void Icon::draw(Canvas& canvas, Point origin, Style ink) const {
    if (origin.column >= canvas.size().columns || origin.row >= canvas.size().rows) {
        return;
    }
    // One terminal cell represents two pixels stacked vertically.
    constexpr unsigned                        kUpper = 1U;
    constexpr unsigned                        kLower = 2U;
    constexpr std::array<std::string_view, 4> kBlocks{" ", "▀", "▄", "█"};
    for (int row = 0; row < kHeight && origin.row < canvas.size().rows - row; ++row) {
        const int kTop = row * kRowsPerCell;
        for (int column = 0; column < kSide && origin.column < canvas.size().columns - column;
             ++column) {
            const auto     kShift     = static_cast<unsigned>(kSide - column - 1);
            const unsigned kMask      = 1U << kShift;
            const auto     kTopBit    = (pixels_[kTop] & kMask) != 0U ? kUpper : 0U;
            const auto     kBottomBit = (pixels_[kTop + 1] & kMask) != 0U ? kLower : 0U;
            canvas.write({.column = origin.column + column, .row = origin.row + row},
                         kBlocks[kTopBit | kBottomBit], ink);
        }
    }
}

}  // namespace cpptui
