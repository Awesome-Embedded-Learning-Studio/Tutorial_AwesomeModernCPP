#include <array>
#include <chrono>
#include <string_view>

#include "cpptui/app.hpp"
#include "cpptui/box.hpp"
#include "cpptui/controls.hpp"
#include "cpptui/desktop.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/graphics.hpp"

namespace {
using namespace cpptui;

constexpr auto       kTrain = std::to_array<std::string_view>({
    " WWWWWWWWWWWWWWWWWWWW   ",
    "WWWWWWWWWWWWWWWWWWWWW   ",
    "W   W   W   W   WBBBBW  ",
    "W   W   W   W   WBBBBBW ",
    "BBBBBBBBBBBBBBBBBBBBBYYW",
    "WWWWWWWWWWWWWWWWWWWWWWWW",
    "  BB  BB         BB  BB ",
    "  BB  BB         BB  BB ",
});
constexpr std::array kPalette{
    Swatch{.symbol = 'W', .color = 0xEAF3FF},
    Swatch{.symbol = 'B', .color = 0x3178AF},
    Swatch{.symbol = 'Y', .color = 0xFFC65C},
};

class Platform final : public Desktop {
public:
    explicit Platform(Size size) : Desktop(size) {
        root().title("海风路站   1 号站台");
        root().padding(3, 1);
        root().add<Sprite>(Length::flex(), kTrain, kPalette);
        auto& status = root().add<Box>(Length::fixed(1), Axis::kRow);
        status.add<Spinner>(Length::flex(), "列车正在进站");
        status.add<Label>(Length::fixed(16), "q 或 Ctrl+C 退出", Tone::kQuiet);
    }

    [[nodiscard]] auto interval() const { return std::chrono::milliseconds{100}; }
};
}  // namespace

int main(int argc, char** argv) {
    return cpptui::Run<Platform>(argc, argv, {.columns = 52, .rows = 16});
}
