#include <iostream>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/splitter.hpp"
#include "waveform.hpp"

int main() {
    using namespace cpptui;
    Splitter splitter(12);
    splitter.arrange({.left = 10, .right = 18, .first_row = 0, .past_row = 2});
    splitter.handle({.action = PointerAction::kPress, .position = {.column = 12}});
    std::cout << "按下：" << splitter.column() << '\n';
    splitter.handle({.action = PointerAction::kMove, .position = {.column = 16}});
    std::cout << "拖动：" << splitter.column() << '\n';
    splitter.handle({.action = PointerAction::kMove, .position = {.column = 40}});
    std::cout << "越界：" << splitter.column() << '\n';
    splitter.cancel();
    std::cout << "Esc 恢复：" << splitter.column() << '\n';

    const int      kDivider = splitter.column();
    constexpr auto kClock   = demo::kChannels.front();
    const auto     kWave    = demo::Trace(kClock, 32);
    Canvas         panel({.columns = 53, .rows = 2});
    panel.write({}, kClock.name, {});
    panel.write({.column = kDivider}, "│", {});
    panel.write({.column = kDivider, .row = 1}, "│", {});
    panel.write({.column = kDivider + 2}, kWave.high, {});
    panel.write({.column = kDivider + 2, .row = 1}, kWave.low, {});
    std::cout << panel.plain_text();
}
