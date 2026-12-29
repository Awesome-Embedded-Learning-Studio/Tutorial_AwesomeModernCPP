#include "cpptui/plot.hpp"

#include <array>
#include <limits>
#include <stdexcept>
#include <string>

#include "check.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"

namespace {

using cpptui::Canvas;
using cpptui::Size;
using cpptui::plot::Blocks;
using cpptui::plot::Braille;
using cpptui::plot::Scale;
using cpptui::test::Check;

constexpr cpptui::Style kInk{.foreground = 0x55EDBD, .background = 0x122134};
constexpr double        kMissing = std::numeric_limits<double>::quiet_NaN();

void check_pixels() {
    constexpr Size kCells{.columns = 2, .rows = 1};
    constexpr Size kDots{.columns = 4, .rows = 4};
    Canvas         canvas(kCells);
    canvas.write({}, "..", {});
    Braille layer(kCells);
    Check(layer.resolution() == kDots, "each terminal cell contains 2 x 4 dots");
    layer.pixel({.column = -1});
    layer.pixel({.column = kDots.columns});
    layer.pixel({.row = kDots.rows});
    for (int row = 0; row < kDots.rows; ++row) {
        layer.pixel({.column = 0, .row = row});
    }
    layer.draw(canvas, {}, kInk);
    Check(canvas.plain_text() == "⡇.\n", "left column uses dots 1, 2, 3 and 7");
    Check(canvas.at({}).style == kInk, "ink applied");
    Check(canvas.at({.column = 1}).style != kInk, "empty cells remain transparent");
    layer.line({.column = 1, .row = 3}, {.column = 1});
    layer.draw(canvas, {.column = 1}, kInk);
    Check(canvas.plain_text() == "⡇⣿\n", "right column merges with existing dots");
}

void check_lines() {
    constexpr Size kCells{.columns = 3, .rows = 1};
    Canvas         canvas(kCells);
    Braille        layer(kCells);
    layer.line({.column = std::numeric_limits<int>::min()},
               {.column = std::numeric_limits<int>::max()});
    layer.draw(canvas, {}, kInk);
    Check(canvas.plain_text() == "⠉⠉⠉\n", "clip distant horizontal endpoints before scanning");
    layer.line({.column = 4, .row = 20}, {.column = 4, .row = -20});
    layer.draw(canvas, {.column = -1}, kInk);
    Check(canvas.plain_text() == "⠉⡏⠉\n", "negative origin clips, reversed vertical stroke merges");

    Braille diagonal(kCells);
    diagonal.line({.column = -2, .row = -2}, {.column = 6, .row = 6});
    diagonal.draw(canvas, {}, kInk);
    Check(canvas.plain_text() == "⠑⢄⠉\n", "clip diagonal without flattening either end");
    diagonal.draw(canvas, {.row = std::numeric_limits<int>::min()}, kInk);
    Braille({}).draw(canvas, {}, kInk);
    Check(canvas.plain_text() == "⠑⢄⠉\n", "offscreen and empty layers do nothing");
}

void check_trace() {
    constexpr Size       kSize{.columns = 3, .rows = 1};
    Canvas               canvas(kSize);
    Braille              layer(kSize);
    constexpr std::array kReadings{-8.0, kMissing, 12.0};
    layer.trace(kReadings, {.low = -5, .high = 5});
    layer.draw(canvas, {}, kInk);
    Check(canvas.plain_text() == "⡀ ⠈\n", "clamp values and leave a break for missing samples");
    constexpr std::array kSingle{0.0};
    layer.trace(kSingle, {});
    layer.draw(canvas, {}, kInk);
    Check(canvas.plain_text() == "⡀ ⢈\n", "single sample at the current time");
    constexpr std::array kConstant{1.0, 1.0};
    layer.trace(kConstant, {});
    layer.draw(canvas, {}, kInk);
    Check(canvas.plain_text() == "⡉⠉⢉\n", "two samples span every dot column");
    bool rejected = false;
    try {
        layer.trace(kSingle, {.low = 2.0, .high = 2.0});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    Check(rejected, "reject empty scale instead of dividing by zero");
}

void check_blocks() {
    constexpr std::array kSeries{0.0, 0.5, 1.0, kMissing};
    Canvas               canvas({.columns = 4, .rows = 4});
    Blocks(canvas, {}, kInk).gauge(4, 0.375);
    Blocks(canvas, {.row = 1}, kInk).sparkline(kSeries, Scale{});
    Blocks(canvas, {.row = 2}, kInk).bars(kSeries, Scale{}, 2);
    Check(canvas.plain_text() == "█▌  \n▁▅█ \n  █ \n ██ \n",
          "partial fill, sparkline and bottom-up bars");
    Blocks(canvas, {.column = -1, .row = -1}, kInk).bars(kSeries, {}, 2);
    Check(canvas.plain_text().starts_with("██  \n"), "clipped bars keep their original baseline");
    Blocks(canvas, {}, kInk).gauge(4, -1.0);
    Check(canvas.plain_text().starts_with("    \n"), "empty gauge clears previous fill");
}

}  // namespace

int main() {
    check_pixels();
    check_lines();
    check_trace();
    check_blocks();
}
