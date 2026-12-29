#pragma once

#include <array>
#include <string_view>

#include "cpptui/canvas.hpp"

namespace cpptui {

/// The same semantic colours feed the interactive controls and the plot legend.
struct Theme {
    std::string_view     name;
    Color                paper;
    Color                panel;
    Color                selected;
    Color                text;
    Color                muted;
    Color                divider;
    std::array<Color, 4> traces;

    [[nodiscard]] constexpr Color accent() const { return traces.front(); }
    [[nodiscard]] constexpr Color warm() const { return traces[1]; }
};

inline constexpr Theme kLagoon{
    .name     = "LAGOON",
    .paper    = 0x0C1421,
    .panel    = 0x131F31,
    .selected = 0x1D3448,
    .text     = 0xEEF5FF,
    .muted    = 0x9BAFCA,
    .divider  = 0x45607B,
    .traces   = {0x59E7C7, 0xFFC176, 0xBD9BFF, 0x76BDFF},
};

inline constexpr Theme kPaper{
    .name     = "PAPER",
    .paper    = 0xF8F4EB,
    .panel    = 0xEDE9DE,
    .selected = 0xDCE9E5,
    .text     = 0x243448,
    .muted    = 0x536376,
    .divider  = 0x8DA6A8,
    .traces   = {0x007663, 0xA84410, 0x6C42A0, 0x135BB0},
};

inline constexpr Theme kPlum{
    .name     = "PLUM",
    .paper    = 0x201827,
    .panel    = 0x2C2135,
    .selected = 0x493049,
    .text     = 0xFFF2E7,
    .muted    = 0xC5A6BA,
    .divider  = 0x785574,
    .traces   = {0xFF998B, 0xFBD274, 0xA5DEC8, 0xCCAEFF},
};

inline constexpr std::array kThemes{kLagoon, kPaper, kPlum};

}  // namespace cpptui
