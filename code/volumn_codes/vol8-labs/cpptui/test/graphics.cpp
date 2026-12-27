#include "cpptui/graphics.hpp"

#include <array>
#include <stdexcept>
#include <string_view>

#include "check.hpp"
#include "cpptui/box.hpp"
#include "cpptui/desktop.hpp"
#include "cpptui/event.hpp"

namespace {
using namespace cpptui;
using cpptui::test::Check;

void pixels() {
    constexpr std::array kPalette{
        Swatch{.symbol = 'A', .color = 0x10AABB},
        Swatch{.symbol = 'B', .color = 0xBBDD00},
    };
    constexpr std::array<std::string_view, 3> kPixels{"AB", "BA", "A "};
    Desktop                                   desk({.columns = 2, .rows = 2});
    desk.root().add<Sprite>(Length::flex(), kPixels, kPalette);
    const auto kCanvas = desk.frame();
    Check(kCanvas.at({}).style.foreground == kPalette.front().color, "upper pixel");
    Check(kCanvas.at({}).style.background == kPalette.back().color, "lower pixel");
    Check(kCanvas.at({.row = 1}).style.background == desk.theme().paper, "odd height");
    bool rejected = false;
    try {
        constexpr std::array<std::string_view, 1> kBad{"!"};
        desk.root().add<Sprite>(Length::flex(), kBad, kPalette);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    Check(rejected, "reject undeclared colour");
}

void ticks() {
    Desktop    desk({.columns = 10, .rows = 1});
    auto&      spinner = desk.root().add<Spinner>(Length::flex(), "读取");
    const auto kStart  = desk.frame().plain_text();
    desk.update(Tick{});
    Check(kStart != desk.frame().plain_text(), "time drives animation");
    spinner.set_running(false);
    const auto kStopped = desk.frame().plain_text();
    desk.update(Tick{});
    Check(kStopped == desk.frame().plain_text(), "paint does not advance the clock");
}
}  // namespace

int main() {
    pixels();
    ticks();
}
