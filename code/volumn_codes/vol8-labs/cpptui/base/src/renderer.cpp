#include "cpptui/renderer.hpp"

#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <utility>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"

namespace cpptui {
namespace {

constexpr auto     kClearScreen = "\x1b[2J";
constexpr auto     kResetStyle  = "\x1b[0m";
constexpr unsigned kChannelBits = 8U;
constexpr Color    kChannelMask = (1U << kChannelBits) - 1;

void append_color(std::string& output, Color color) {
    const auto kRed   = (color >> (2U * kChannelBits)) & kChannelMask;
    const auto kGreen = (color >> kChannelBits) & kChannelMask;
    const auto kBlue  = color & kChannelMask;
    std::format_to(std::back_inserter(output), "{};{};{}", kRed, kGreen, kBlue);
}

void append_style(std::string& output, Style style) {
    output += "\x1b[38;2;";
    append_color(output, style.foreground);
    output += ";48;2;";
    append_color(output, style.background);
    output += 'm';
}

}  // namespace

std::string Renderer::render(Canvas frame) {
    const Size           kSize    = frame.size();
    const bool           kRepaint = !previous_ || previous_->size() != kSize;
    std::string          output   = kRepaint ? kClearScreen : "";
    std::optional<Style> active;
    for (int row = 0; row < kSize.rows; ++row) {
        int cursor = -1;
        for (int column = 0; column < kSize.columns; ++column) {
            const Point kPoint{.column = column, .row = row};
            const auto& cell = frame.at(kPoint);
            if (cell.columns == 0 || (!kRepaint && cell == previous_->at(kPoint))) {
                continue;
            }
            if (column != cursor) {
                // Only the wire format uses one-based positions, with the row first.
                std::format_to(std::back_inserter(output), "\x1b[{};{}H", row + 1, column + 1);
            }
            if (active != cell.style) {
                append_style(output, cell.style);
                active = cell.style;
            }
            output += cell.text;
            cursor = column + cell.columns;
        }
    }
    if (active) {
        output += kResetStyle;
    }
    previous_ = std::move(frame);
    return output;
}

}  // namespace cpptui
