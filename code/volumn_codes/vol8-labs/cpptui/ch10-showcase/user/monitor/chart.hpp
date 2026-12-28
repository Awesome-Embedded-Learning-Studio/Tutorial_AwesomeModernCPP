#pragma once

#include <array>
#include <string>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "telemetry.hpp"

namespace cpptui::demo {

namespace palette {
inline constexpr Color                                     kPaper    = 0x0B1423;
inline constexpr Color                                     kPanel    = 0x142238;
inline constexpr Color                                     kSelected = 0x1E354A;
inline constexpr Color                                     kText     = 0xECF4FF;
inline constexpr Color                                     kMuted    = 0x9DB2CF;
inline constexpr Color                                     kTrack    = 0x263D56;
inline constexpr Color                                     kMint     = 0x54EACB;
inline constexpr Color                                     kGold     = 0xFFCA7A;
inline constexpr Color                                     kIris     = 0xB9A0FF;
inline constexpr Color                                     kSky      = 0x76C6FF;
inline constexpr std::array<Color, Telemetry::kProbeCount> kProbes{kMint, kGold, kIris, kSky};
}  // namespace palette

[[nodiscard]] std::string Reading(const Probe& probe, double value);

/// 主曲线、坐标轴和统计值使用同一段采样数据。
struct Chart {
    const Probe& probe;
    int          seconds;
    Color        color;

    void draw(Canvas& canvas, Rect area) const;
};

}  // namespace cpptui::demo
