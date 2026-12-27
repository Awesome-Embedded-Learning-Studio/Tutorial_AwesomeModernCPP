#include "cpptui/painter.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/text.hpp"

namespace cpptui {

Painter::Painter(Canvas& canvas, Rect bounds) : canvas_(canvas), bounds_(bounds) {
    if (bounds.left < 0 || bounds.top < 0 || bounds.empty()) {
        bounds_ = {};
        return;
    }
    bounds_.width  = std::clamp(canvas.size().columns - bounds.left, 0, bounds.width);
    bounds_.height = std::clamp(canvas.size().rows - bounds.top, 0, bounds.height);
}

int Painter::width() const {
    return bounds_.width;
}

int Painter::height() const {
    return bounds_.height;
}

void Painter::text(int column, int row, std::string_view text, Style style) {
    if (row < 0 || row >= height() || column >= width()) {
        return;
    }
    while (column < 0 && !text.empty()) {
        column += NextGlyph(text).columns;
    }
    if (!text.empty() && column < width()) {
        canvas_.write({.column = bounds_.left + column, .row = bounds_.top + row}, text, style,
                      width() - column);
    }
}

void Painter::centered(int row, std::string_view text, Style style) {
    this->text(std::max(0, (width() - TextWidth(text)) / 2), row, text, style);
}

void Painter::line(int row, Style style) {
    text(0, row, std::string(static_cast<std::size_t>(width()), ' '), style);
}

void Painter::fill(Style style) {
    if (bounds_.empty()) {
        return;
    }
    if (width() == canvas_.size().columns) {
        canvas_.clear_rows(bounds_.top, bounds_.top + height(), style);
        return;
    }
    const std::string kBlanks(static_cast<std::size_t>(width()), ' ');
    for (int row = 0; row < height(); ++row) {
        text(0, row, kBlanks, style);
    }
}

void Painter::border(Style style) {
    constexpr int kEdges = 2;
    if (width() < kEdges || height() < kEdges) {
        return;
    }
    std::string rule;
    for (int i = 0; i < width() - kEdges; ++i) {
        rule += "─";
    }
    text(0, 0, "╭" + rule + "╮", style);
    text(0, height() - 1, "╰" + rule + "╯", style);
    for (int row = 1; row < height() - 1; ++row) {
        text(0, row, "│", style);
        text(width() - 1, row, "│", style);
    }
}

}  // namespace cpptui
