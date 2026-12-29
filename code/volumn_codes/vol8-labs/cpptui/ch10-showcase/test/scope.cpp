#include "scope.hpp"

#include <array>
#include <string>

#include "check.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/splitter.hpp"
#include "cpptui/text.hpp"
#include "waveform.hpp"

namespace {

using cpptui::Key;
using cpptui::Pointer;
using cpptui::PointerAction;
using cpptui::Resize;
using cpptui::Size;
using cpptui::demo::Scope;
using cpptui::test::Check;

Pointer mouse(PointerAction action, int column, int row) {
    return {.action = action, .position = {.column = column, .row = row}};
}

void check_capture() {
    cpptui::Splitter divider(20);
    divider.arrange({.left = 10, .right = 30, .first_row = 3, .past_row = 12});
    Check(!divider.handle(mouse(PointerAction::kPress, 20, 12)), "below the track");
    Check(!divider.handle(mouse(PointerAction::kPress, 24, 4)), "outside divider");
    Check(!divider.handle(mouse(PointerAction::kMove, 30, 4)), "not captured");
    Check(divider.handle(mouse(PointerAction::kPress, 20, 4)), "press divider");
    Check(divider.handle(mouse(PointerAction::kMove, 50, 15)), "move outside track");
    Check(divider.column() == 30, "clamp at right");
    divider.cancel();
    Check(!divider.dragging() && divider.column() == 20, "cancel restores origin");
    divider.handle(mouse(PointerAction::kPress, 20, 3));
    divider.handle(mouse(PointerAction::kRelease, 5, 15));
    Check(!divider.dragging() && divider.column() == 10, "commit at left");
}

void check_scope() {
    constexpr Size kNormal{.columns = 88, .rows = 24};
    Scope          scope(kNormal);
    const auto     kOpening = scope.frame().plain_text();
    scope.update(mouse(PointerAction::kPress, 22, 6));
    scope.update(mouse(PointerAction::kMove, 14, 23));
    Check(scope.frame().plain_text().contains("拖动中"), "capture persists below chart");
    Check(!scope.frame().plain_text().contains("0x"), "hide clipped values");
    Check(scope.frame().plain_text().contains("MOSI 发 "), "clip between whole characters");
    scope.update(Key::kCancel);
    Check(scope.frame().plain_text() == kOpening, "escape restores screen");
    scope.update(Key::kDown);
    scope.update(Key::kToggle);
    scope.update(Key::kUp);
    Check(scope.frame().plain_text().contains("[ ] MOSI"), "focus does not change visibility");
    scope.update(mouse(PointerAction::kPress, 3, 10));
    Check(scope.frame().plain_text().contains("通道  4/4"), "click to show MOSI");
    scope.update(Key::kTheme);
    Check(scope.frame().plain_text().contains("PAPER"), "switch palette");
    scope.update(Resize{.size = {.columns = 1, .rows = 1}});
    Check(scope.frame().plain_text() == "Q\n", "tiny window");
    scope.update(Resize{.size = kNormal});
    Check(scope.frame().plain_text().contains("0xB2"), "recover after resize");
    Check(!scope.update(Key::kQuit), "quit");
}

void check_waves() {
    constexpr std::array kWidths{24, 25, 33, 60, 101};
    for (const auto& channel : cpptui::demo::kChannels) {
        for (const int kWidth : kWidths) {
            const auto kWave = cpptui::demo::Trace(channel, kWidth);
            Check(cpptui::TextWidth(kWave.high) == kWidth + 1, "upper trace alignment");
            Check(cpptui::TextWidth(kWave.low) == kWidth + 1, "lower trace alignment");
        }
    }
}

}  // namespace

int main() {
    check_capture();
    check_scope();
    check_waves();
}
