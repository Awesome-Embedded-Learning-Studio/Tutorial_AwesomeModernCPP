#include "chart.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <numeric>
#include <span>
#include <string>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/plot.hpp"
#include "cpptui/text.hpp"
#include "telemetry.hpp"

namespace cpptui::demo {
namespace {

constexpr Style kLabels{.foreground = palette::kMuted, .background = palette::kPaper};
constexpr Style kAxes{.foreground = 0x53708B, .background = palette::kPaper};
constexpr Style kGrid{.foreground = 0x2A415C, .background = palette::kPaper};
constexpr int   kScaleColumns = 4;  // "3.40" 或 "1000"
constexpr int   kAxisOffset   = kScaleColumns + 1;
constexpr int   kTimeRows     = 2;
constexpr int   kStatRows     = 2;
constexpr int   kRoomyHeight  = 11;
constexpr int   kStatWidth    = 45;

void draw_heading(Canvas& canvas, Rect area, const Chart& chart) {
    const Style kAccent{.foreground = chart.color, .background = palette::kPaper};
    const auto& probe   = chart.probe;
    const auto  kName   = std::format("● {}", probe.label);
    const auto  kValue  = Reading(probe, probe.samples.back());
    const auto  kWindow = area.width >= kStatWidth ? std::format("最近 {} s", chart.seconds)
                                                   : std::format("{} s", chart.seconds);
    canvas.write({.column = area.left, .row = area.top}, kName, kAccent);
    canvas.write({.column = area.left + TextWidth(kName) + 2, .row = area.top}, kValue,
                 {.foreground = palette::kText, .background = palette::kPaper});
    canvas.write({.column = area.left + area.width - TextWidth(kWindow), .row = area.top}, kWindow,
                 kLabels);
}

void draw_scale(Canvas& canvas, Rect graph, const Probe& probe) {
    constexpr int kDotSpacing = 2;
    const int     kAxis       = graph.left - 1;
    const int     kLast       = graph.height - 1;
    for (int offset = 0; offset < graph.height; ++offset) {
        const int  kRow    = graph.top + offset;
        const bool kCenter = graph.height >= 5 && offset == kLast / 2;
        if (offset != 0 && offset != kLast && !kCenter) {
            canvas.write({.column = kAxis, .row = kRow}, "│", kAxes);
            continue;
        }
        const auto&  scale     = probe.scale;
        const double kEndpoint = offset == 0 ? scale.high : scale.low;
        const double kValue    = kCenter ? std::midpoint(scale.low, scale.high) : kEndpoint;
        const auto   kLabel    = std::format("{:.{}f}", kValue, probe.decimals);
        canvas.write({.column = kAxis - 1 - TextWidth(kLabel), .row = kRow}, kLabel, kLabels);
        canvas.write({.column = kAxis, .row = kRow}, "├", kAxes);
        for (int column = graph.left; column < graph.left + graph.width; column += kDotSpacing) {
            canvas.write({.column = column, .row = kRow}, "·", kGrid);
        }
    }
}

void draw_time(Canvas& canvas, Rect graph, int seconds) {
    constexpr int kWideGraph = 36;
    const int     kIntervals = graph.width >= kWideGraph ? 4 : 2;
    const int     kAxis      = graph.top + graph.height;
    const int     kEnd       = graph.left + graph.width - 1;
    canvas.write({.column = graph.left - 1, .row = kAxis}, "└", kAxes);
    for (int column = graph.left; column < kEnd; ++column) {
        canvas.write({.column = column, .row = kAxis}, "─", kAxes);
    }
    canvas.write({.column = kEnd, .row = kAxis}, "┘", kAxes);
    for (int i = 0; i < kIntervals; ++i) {
        const int kColumn = graph.left + (((graph.width - 1) * i) / kIntervals);
        if (i != 0) {
            for (int row = graph.top; row < kAxis; ++row) {
                canvas.write({.column = kColumn, .row = row}, "┊", kGrid);
            }
            canvas.write({.column = kColumn, .row = kAxis}, "┴", kAxes);
        }
        const auto kLabel = std::format("-{}s", seconds - ((seconds * i) / kIntervals));
        canvas.write({.column = kColumn - (TextWidth(kLabel) / 2), .row = kAxis + 1}, kLabel,
                     kLabels);
    }
    canvas.write({.column = kEnd + 1 - TextWidth("现在"), .row = kAxis + 1}, "现在", kLabels);
}

void draw_stats(Canvas& canvas, Rect area, const Probe& probe, std::span<const double> samples) {
    const auto       kExtremes = std::ranges::minmax(samples);
    const double     kSum      = std::accumulate(samples.begin(), samples.end(), 0.0);
    const double     kMean     = kSum / static_cast<double>(samples.size());
    const std::array kStats{
        std::format("最低 {}", Reading(probe, kExtremes.min)),
        std::format("均值 {}", Reading(probe, kMean)),
        std::format("峰值 {}", Reading(probe, kExtremes.max)),
    };
    const int kRow = area.top + area.height - 1;
    for (std::size_t i = 0; i < kStats.size(); ++i) {
        const auto& text    = kStats[i];
        const int   kSpace  = area.width - TextWidth(text);
        const int   kOffset = static_cast<int>((i * kSpace) / (kStats.size() - 1));
        canvas.write({.column = area.left + kOffset, .row = kRow}, text, kLabels);
    }
}

}  // namespace

std::string Reading(const Probe& probe, double value) {
    return std::format("{:.{}f} {}", value, probe.decimals, probe.unit);
}

void Chart::draw(Canvas& canvas, Rect area) const {
    const auto kSamples = probe.recent(seconds);
    draw_heading(canvas, area, *this);
    const bool kRoomy     = area.height >= kRoomyHeight;
    const int  kHeader    = kRoomy ? 2 : 1;
    const bool kShowStats = kRoomy && area.width >= kStatWidth;
    const Rect kGraph{
        .left   = area.left + kAxisOffset + 1,
        .top    = area.top + kHeader,
        .width  = area.width - kAxisOffset - 1,
        .height = area.height - kHeader - kTimeRows - (kShowStats ? kStatRows : 0),
    };
    draw_scale(canvas, kGraph, probe);
    draw_time(canvas, kGraph, seconds);
    plot::Braille line({.columns = kGraph.width, .rows = kGraph.height});
    line.trace(kSamples, probe.scale);
    line.draw(canvas, {.column = kGraph.left, .row = kGraph.top},
              {.foreground = color, .background = palette::kPaper});
    if (kShowStats) {
        draw_stats(canvas, area, probe, kSamples);
    }
}

}  // namespace cpptui::demo
