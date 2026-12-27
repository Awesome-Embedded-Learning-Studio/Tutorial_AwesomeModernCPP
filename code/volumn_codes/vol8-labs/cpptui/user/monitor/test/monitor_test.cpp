#include "monitor.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <string>

#include "check.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "telemetry.hpp"

namespace {

using cpptui::Key;
using cpptui::Resize;
using cpptui::Size;
using cpptui::TextInput;
using cpptui::Tick;
using cpptui::demo::Monitor;
using cpptui::test::Check;

constexpr Size kDefault{.columns = 88, .rows = 26};

void check_samples() {
    cpptui::demo::Telemetry telemetry;
    const auto&             probes      = telemetry.probes();
    const auto&             current     = probes.front();
    const auto&             voltage     = probes[1];
    const auto&             power       = probes[2];
    const auto&             temperature = probes.back();
    const auto              kInitial    = current.samples.back();
    telemetry.advance();
    const auto kLastSecond = current.recent(1);
    Check(kLastSecond.size() == cpptui::demo::kSampleRate + 1, "include both window endpoints");
    Check(kLastSecond[kLastSecond.size() - 2] == kInitial, "move the last sample into history");
    constexpr double kMilliPerUnit = 1000.0;
    const double     kWatts = current.samples.back() * voltage.samples.back() / kMilliPerUnit;
    Check(std::abs(kWatts - power.samples.back()) < 1e-9, "power is derived from the same sample");
    Check(temperature.samples.front() != temperature.samples.back(),
          "history is populated at startup");
}

void check_timing() {
    Monitor    monitor(kDefault);
    const auto kFirst = monitor.frame().plain_text();
    Check(kFirst.contains("模拟数据") && kFirst.contains("采样中"), "identify simulated input");
    Check(monitor.interval() == cpptui::demo::kPeriod, "sampling interval");
    monitor.update(Tick{});
    Check(monitor.frame().plain_text() != kFirst, "tick updates the display");
    monitor.update(TextInput{" "});
    const auto kPaused = monitor.frame().plain_text();
    Check(kPaused.contains("已暂停") && monitor.interval() == std::chrono::milliseconds::zero(),
          "pause cancels the timer");
    monitor.update(Tick{});
    Check(monitor.frame().plain_text() == kPaused, "ignore a queued tick while paused");
    monitor.update(Key::kToggle);
    monitor.update(Tick{});
    Check(monitor.frame().plain_text().contains("采样中"), "Enter resumes");
    Check(!monitor.update(TextInput{"q"}) && !monitor.update(TextInput{"Q"}) &&
              !monitor.update(Key::kQuit),
          "all quit paths");
}

void check_layout() {
    Monitor monitor(kDefault);
    monitor.update(Key::kUp);
    Check(monitor.frame().plain_text().contains("● 芯片温度"), "wrap from first probe to last");
    monitor.update(cpptui::Pointer{
        .action   = cpptui::PointerAction::kPress,
        .position = {.column = kDefault.columns - 1, .row = 9},
    });
    Check(monitor.frame().plain_text().contains("● 电源电压"), "click inside the second tile");
    monitor.update(Key::kLeft);
    Check(monitor.frame().plain_text().contains("最近 8 s"), "shorten the window");
    monitor.update(Key::kRight);
    const auto           kWide = monitor.frame().plain_text();
    constexpr std::array kCompact{
        Size{.columns = 48, .rows = 16},
        Size{.columns = 30, .rows = 8},
    };
    for (const auto kSize : kCompact) {
        monitor.update(Resize{.size = kSize});
        const auto kNarrow = monitor.frame().plain_text();
        Check(kNarrow.contains("● 电源电压") && kNarrow.contains("模拟数据"),
              "compact mode keeps the selected trace");
        Check(!kNarrow.contains("芯片温度"), "hide sidebar on narrow screens");
    }
    monitor.update(Resize{.size = {.columns = 1, .rows = 1}});
    Check(monitor.frame().plain_text() == "Q\n", "quit hint on a single cell");
    monitor.update(Resize{.size = kDefault});
    Check(monitor.frame().plain_text() == kWide, "resizing does not sample or reset selection");
}

}  // namespace

int main() {
    check_samples();
    check_timing();
    check_layout();
}
