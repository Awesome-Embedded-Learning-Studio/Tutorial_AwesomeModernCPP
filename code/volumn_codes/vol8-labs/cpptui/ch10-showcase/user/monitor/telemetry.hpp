#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "cpptui/plot.hpp"

namespace cpptui::demo {

inline constexpr int        kSampleRate = 10;
inline constexpr auto       kPeriod     = std::chrono::milliseconds{1000} / kSampleRate;
inline constexpr std::array kWindows{4, 8, 12, 24};  // 秒
inline constexpr int        kRamKib = 192;

/// 时间窗两端都需要采样点。例如 10 Hz 下画 1 秒的数据需要 11 个点。
struct Probe {
    std::string_view                                        label;
    std::string_view                                        unit;
    int                                                     decimals{};
    plot::Scale                                             scale;
    std::array<double, (kWindows.back() * kSampleRate) + 1> samples{};

    void                                  push(double value);
    [[nodiscard]] std::span<const double> recent(int seconds) const;
};

/// 模拟板上各路测量值，时间只随 advance 前进，不读取墙上时钟或硬件。
class Telemetry {
public:
    static constexpr std::size_t kProbeCount = 4;
    using Probes                             = std::array<Probe, kProbeCount>;

    Telemetry();
    void                        advance();
    [[nodiscard]] const Probes& probes() const;
    [[nodiscard]] std::uint64_t ticks() const;
    [[nodiscard]] double        load() const;
    [[nodiscard]] int           used_kib() const;

private:
    Probes        probes_;
    std::uint64_t ticks_{};
    double        load_{};
    int           used_kib_{};
};

}  // namespace cpptui::demo
