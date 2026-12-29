#include "cpptui/canvas.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "cpptui/geometry.hpp"
#include "cpptui/text.hpp"

namespace cpptui {
namespace {

std::size_t area(Size size) {
    if (size.columns < 0 || size.rows < 0) {
        throw std::invalid_argument("Negative canvas size");
    }
    const auto kColumns = static_cast<std::size_t>(size.columns);
    const auto kRows    = static_cast<std::size_t>(size.rows);
    if (kRows != 0 && kColumns > std::numeric_limits<std::size_t>::max() / kRows) {
        throw std::length_error("Canvas is too large");
    }
    return kColumns * kRows;
}

}  // namespace

Canvas::Canvas(Size size, Style paper) : size_(size), cells_(area(size), Cell{.style = paper}) {}

Size Canvas::size() const {
    return size_;
}

std::size_t Canvas::index(Point point) const {
    if (point.column < 0 || point.column >= size_.columns || point.row < 0 ||
        point.row >= size_.rows) {
        throw std::out_of_range("Point outside canvas");
    }
    return (static_cast<std::size_t>(point.row) * size_.columns) + point.column;
}

const Cell& Canvas::at(Point point) const {
    return cells_[index(point)];
}

void Canvas::clear_rows(int first, int past, Style style) {
    if (first < 0 || past < first || past > size_.rows) {
        throw std::out_of_range("Rows outside canvas");
    }
    const auto kColumns = static_cast<std::size_t>(size_.columns);
    const auto kRows    = std::span(cells_).subspan(first * kColumns, (past - first) * kColumns);
    std::ranges::fill(kRows, Cell{.style = style});
}

void Canvas::erase_glyph(std::size_t offset) {
    // A narrow overwrite on either half must also clear its former neighbour.
    if (cells_[offset].columns == 0) {
        --offset;
    }
    if (cells_[offset].columns == kWideColumns) {
        const Cell kBlank{.style = cells_[offset].style};
        cells_[offset]     = kBlank;
        cells_[offset + 1] = kBlank;
    }
}

void Canvas::write(Point start, std::string_view text, Style style, int budget) {
    if (start.row < 0 || start.row >= size_.rows || start.column >= size_.columns) {
        return;
    }
    while (!text.empty() && budget > 0 && start.column < size_.columns) {
        auto glyph = NextGlyph(text);
        if (glyph.columns > budget || start.column > size_.columns - glyph.columns) {
            break;
        }
        if (start.column >= 0) {
            const auto kOffset = index(start);
            erase_glyph(kOffset);
            if (glyph.columns == kWideColumns) {
                erase_glyph(kOffset + 1);
                cells_[kOffset + 1] = {.text = {}, .style = style, .columns = 0};
            }
            cells_[kOffset] = {
                .text    = std::move(glyph.text),
                .style   = style,
                .columns = glyph.columns,
            };
        }
        start.column += glyph.columns;
        budget -= glyph.columns;
    }
}

std::string Canvas::plain_text() const {
    std::string result;
    for (int row = 0; row < size_.rows; ++row) {
        for (int column = 0; column < size_.columns; ++column) {
            result += at({.column = column, .row = row}).text;
        }
        result += '\n';
    }
    return result;
}

}  // namespace cpptui
