#include "telemetry.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>

namespace cpptui::demo {
namespace {

constexpr double kMilliPerUnit = 1000.0;
constexpr double kWorkCycle    = 4.6;

double wave(double seconds, double period) {
    constexpr double kTurn = 2.0 * std::numbers::pi;
    return std::sin(kTurn * seconds / period);
}

// 模拟周期性工作负载和几个频率更高的短任务。振幅之和小于 0.5。
double cpu_load(double seconds) {
    return 0.5 + (0.27 * wave(seconds, kWorkCycle)) + (0.105 * wave(seconds, 1.7)) +
           (0.05 * wave(seconds, 0.8)) + (0.028 * wave(seconds, 0.36));
}

}  // namespace

void Probe::push(double value) {
    std::shift_left(samples.begin(), samples.end(), 1);
    samples.back() = value;
}

std::span<const double> Probe::recent(int seconds) const {
    const int  kDuration = std::clamp(seconds, 0, kWindows.back());
    const auto kCount    = (static_cast<std::size_t>(kDuration) * kSampleRate) + 1;
    return std::span(samples).last(kCount);
}

Telemetry::Telemetry()
    : probes_{
          Probe{
              .label    = "负载电流",
              .unit     = "mA",
              .decimals = 0,
              .scale    = {.low = 0, .high = 1000},
          },
          Probe{
              .label    = "电源电压",
              .unit     = "V",
              .decimals = 2,
              .scale    = {.low = 3.2, .high = 3.4},
          },
          Probe{
              .label    = "负载功率",
              .unit     = "W",
              .decimals = 2,
              .scale    = {.low = 0, .high = 3.2},
          },
          Probe{
              .label    = "芯片温度",
              .unit     = "°C",
              .decimals = 1,
              .scale    = {.low = 40, .high = 56},
          },
      } {
    // 预填历史，使第一帧和滚动后的曲线来自同一套模型。
    for (std::size_t i = 0; i < probes_.front().samples.size(); ++i) {
        advance();
    }
}

void Telemetry::advance() {
    const double kSeconds = static_cast<double>(ticks_) / kSampleRate;
    ++ticks_;
    load_ = cpu_load(kSeconds);
    used_kib_ =
        static_cast<int>(std::lround(96.0 + (36.0 * load_) + (14.0 * wave(kSeconds, 11.0))));

    // 负载越大，电源内阻带来的压降越明显。功率使用同一时刻的电流和电压计算。
    constexpr double kIdleMa         = 65.0;
    constexpr double kLoadMa         = 840.0;
    constexpr double kSupplyVolts    = 3.36;
    constexpr double kResistanceOhms = 0.16;
    const double     kCurrentMa      = kIdleMa + (kLoadMa * load_) + (17.0 * wave(kSeconds, 0.5));
    const double     kAmps           = kCurrentMa / kMilliPerUnit;
    const double kVolts = kSupplyVolts - (kResistanceOhms * kAmps) + (0.009 * wave(kSeconds, 0.9));
    const double kDegrees =
        48.0 + (4.0 * wave(kSeconds, 15.0)) + (1.4 * wave(kSeconds - 1.0, kWorkCycle));
    auto& [current, voltage, power, temperature] = probes_;
    current.push(kCurrentMa);
    voltage.push(kVolts);
    power.push(kVolts * kAmps);
    temperature.push(kDegrees);
}

const Telemetry::Probes& Telemetry::probes() const {
    return probes_;
}

std::uint64_t Telemetry::ticks() const {
    return ticks_;
}

double Telemetry::load() const {
    return load_;
}

int Telemetry::used_kib() const {
    return used_kib_;
}

}  // namespace cpptui::demo
