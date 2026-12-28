#include "cpptui/graphics.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "cpptui/canvas.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {
namespace {

constexpr std::array<std::string_view, 8> kFrames{"⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧"};
constexpr int                             kPixelRows = 2;

}  // namespace

Sprite::Sprite(std::span<const std::string_view> rows, std::span<const Swatch> palette)
    : Widget(false) {
    if (rows.empty() || rows.front().empty() || !std::in_range<int>(rows.size()) ||
        !std::in_range<int>(rows.front().size())) {
        throw std::invalid_argument("Invalid sprite size");
    }
    width_  = static_cast<int>(rows.front().size());
    height_ = static_cast<int>(rows.size());
    if (rows.size() > pixels_.max_size() / rows.front().size()) {
        throw std::length_error("Too many pixels");
    }
    pixels_.reserve(rows.front().size() * rows.size());
    for (const auto kRow : rows) {
        if (kRow.size() != rows.front().size()) {
            throw std::invalid_argument("Inconsistent sprite row width");
        }
        for (const char kSymbol : kRow) {
            if (kSymbol == ' ') {
                pixels_.emplace_back(std::nullopt);
                continue;
            }
            const auto kEntry = std::ranges::find(palette, kSymbol, &Swatch::symbol);
            if (kEntry == palette.end()) {
                throw std::invalid_argument("Missing sprite colour");
            }
            pixels_.emplace_back(kEntry->color);
        }
    }
}

Color Sprite::pixel(int column, int row, Color paper) const {
    if (row >= height_) {
        return paper;
    }
    const auto kIndex = (static_cast<std::size_t>(row) * width_) + column;
    return pixels_[kIndex].value_or(paper);
}

void Sprite::paint(Painter& painter, const Look& look) const {
    const int kRows = (height_ / kPixelRows) + (height_ % kPixelRows);
    const int kLeft = (painter.width() - width_) / 2;
    const int kTop  = (painter.height() - kRows) / 2;
    for (int row = 0; row < kRows; ++row) {
        const int kPixel = row * kPixelRows;
        for (int column = 0; column < width_; ++column) {
            // The upper half block uses the foreground, leaving the background visible below.
            const Style kInk{
                .foreground = pixel(column, kPixel, look.theme.paper),
                .background = pixel(column, kPixel + 1, look.theme.paper),
            };
            painter.text(kLeft + column, kTop + row,
                         kInk.foreground == look.theme.paper && kInk.background == look.theme.paper
                             ? " "
                             : "▀",
                         kInk);
        }
    }
}

Spinner::Spinner(std::string message) : Widget(false), message_(std::move(message)) {}

void Spinner::tick() {
    if (running_) {
        frame_ = (frame_ + 1) % kFrames.size();
    }
}

void Spinner::set_message(std::string message) {
    message_ = std::move(message);
}

void Spinner::set_running(bool running) {
    running_ = running;
}

void Spinner::paint(Painter& painter, const Look& look) const {
    const int   kRow = painter.height() / 2;
    const Style kInk{.foreground = look.theme.accent(), .background = look.theme.paper};
    painter.text(0, kRow, running_ ? kFrames[frame_] : "●", kInk);
    constexpr int kMessageColumn = 2;
    painter.text(kMessageColumn, kRow, message_, kInk);
}

}  // namespace cpptui
