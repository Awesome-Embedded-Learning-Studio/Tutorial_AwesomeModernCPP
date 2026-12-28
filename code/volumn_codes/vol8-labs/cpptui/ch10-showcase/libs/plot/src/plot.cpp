#include "cpptui/plot.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"

namespace cpptui::plot {
namespace {

// Unicode 盲文的第七、八点都在最下方，不是逐行编号。
constexpr std::array kDotMasks{
    std::array<std::uint8_t, 2>{0x01, 0x08},
    std::array<std::uint8_t, 2>{0x02, 0x10},
    std::array<std::uint8_t, 2>{0x04, 0x20},
    std::array<std::uint8_t, 2>{0x40, 0x80},
};
constexpr int kDotColumns = static_cast<int>(kDotMasks.front().size());
constexpr int kDotRows    = static_cast<int>(kDotMasks.size());
constexpr int kMaxCells   = std::numeric_limits<int>::max();

std::size_t cell_count(Size size) {
    if (size.columns < 0 || size.rows < 0) {
        throw std::invalid_argument("Negative plot size");
    }
    const auto kColumns = static_cast<std::size_t>(size.columns);
    const auto kRows    = static_cast<std::size_t>(size.rows);
    if (size.columns > kMaxCells / kDotColumns || size.rows > kMaxCells / kDotRows ||
        (kRows != 0 && kColumns > std::numeric_limits<std::size_t>::max() / kRows)) {
        throw std::length_error("Plot resolution is too large");
    }
    return kColumns * kRows;
}

// U+2800 到 U+28FF 的 UTF-8 只差两个续字节中的八个位。
std::array<char, 3> braille_bytes(unsigned mask) {
    constexpr unsigned kPayloadBits = 6;
    constexpr unsigned kPayloadMask = 0x3F;
    return {
        static_cast<char>(0xE2),
        static_cast<char>(0xA0U | (mask >> kPayloadBits)),
        static_cast<char>(0x80U | (mask & kPayloadMask)),
    };
}

struct Interval {
    int first;
    int past;
};

// 先将画布边界换算成局部坐标，写入时 origin + offset 就不会溢出。
Interval visible(int origin, int length, int limit) {
    const auto kOffset = [origin, length](int boundary) {
        const auto kDistance = static_cast<long long>(boundary) - origin;
        return static_cast<int>(std::clamp<long long>(kDistance, 0, std::max(length, 0)));
    };
    return {.first = kOffset(0), .past = kOffset(limit)};
}

int sample_columns(std::span<const double> samples) {
    return static_cast<int>(std::min<std::size_t>(samples.size(), kMaxCells));
}

constexpr int kSteps = 8;
using Gradient       = std::array<std::string_view, kSteps + 1>;
constexpr Gradient kVertical{" ", "▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
constexpr Gradient kHorizontal{" ", "▏", "▎", "▍", "▌", "▋", "▊", "▉", "█"};

// 只对整条进度取整，再求每一格应当显示几级，避免逐格累积误差。
std::size_t fill_level(double fraction, int cells, int offset) {
    const auto kFilled = std::llround(fraction * cells * kSteps);
    const auto kBefore = static_cast<long long>(offset) * kSteps;
    return static_cast<std::size_t>(std::clamp<long long>(kFilled - kBefore, 0, kSteps));
}

}  // namespace

double Scale::fraction(double value) const {
    const double kWidth = high - low;
    if (!std::isfinite(kWidth) || kWidth <= 0.0) {
        throw std::invalid_argument("Plot scale requires a positive finite span");
    }
    return std::isfinite(value) ? (std::clamp(value, low, high) - low) / kWidth : 0.0;
}

Braille::Braille(Size cells) : cells_(cells), masks_(cell_count(cells)) {}

Size Braille::resolution() const {
    return {.columns = cells_.columns * kDotColumns, .rows = cells_.rows * kDotRows};
}

void Braille::pixel(Point dot) {
    const auto kSize = resolution();
    if (dot.column < 0 || dot.row < 0 || dot.column >= kSize.columns || dot.row >= kSize.rows) {
        return;
    }
    const auto kRow    = static_cast<std::size_t>(dot.row / kDotRows);
    const auto kOffset = (kRow * cells_.columns) + (dot.column / kDotColumns);
    masks_[kOffset] |= kDotMasks[dot.row % kDotRows][dot.column % kDotColumns];
}

void Braille::line(Point first, Point last) {
    if (first == last) {
        pixel(first);
        return;
    }

    // 沿跨度更长的轴逐点扫描。只遍历该轴的可见区间，另一轴交给 pixel 裁剪。
    // 端点即使相隔数十亿个点，循环次数也不会超过图的分辨率。
    const auto kWidth  = std::abs(static_cast<double>(last.column) - first.column);
    const auto kHeight = std::abs(static_cast<double>(last.row) - first.row);
    const bool kSteep  = kHeight > kWidth;
    if (kSteep) {
        std::swap(first.column, first.row);
        std::swap(last.column, last.row);
    }
    if (first.column > last.column) {
        std::swap(first, last);
    }
    const int    kLimit = kSteep ? resolution().rows : resolution().columns;
    const int    kEnd   = std::min(last.column, kLimit - 1);
    const double kSpan  = static_cast<double>(last.column) - first.column;
    for (int column = std::max(first.column, 0); column <= kEnd; ++column) {
        const double kRatio = (static_cast<double>(column) - first.column) / kSpan;
        const int    kRow   = static_cast<int>(std::lround(std::lerp(first.row, last.row, kRatio)));
        pixel(kSteep ? Point{.column = kRow, .row = column} : Point{.column = column, .row = kRow});
    }
}

void Braille::trace(std::span<const double> samples, Scale scale) {
    const auto kSize = resolution();
    if (samples.empty() || kSize.columns == 0 || kSize.rows == 0) {
        return;
    }
    std::optional<Point> previous;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        if (!std::isfinite(samples[i])) {
            previous.reset();
            continue;
        }
        const double kTime = samples.size() == 1
                                 ? 1.0
                                 : static_cast<double>(i) / static_cast<double>(samples.size() - 1);
        const double kLevel = scale.fraction(samples[i]);
        const Point  kDot{
            .column = static_cast<int>(std::lround(kTime * (kSize.columns - 1))),
            .row    = static_cast<int>(std::lround((1.0 - kLevel) * (kSize.rows - 1))),
        };
        line(previous.value_or(kDot), kDot);
        previous = kDot;
    }
}

void Braille::draw(Canvas& canvas, Point origin, Style ink) const {
    const auto kRows    = visible(origin.row, cells_.rows, canvas.size().rows);
    const auto kColumns = visible(origin.column, cells_.columns, canvas.size().columns);
    for (int row = kRows.first; row < kRows.past; ++row) {
        const auto kStart = static_cast<std::size_t>(row) * cells_.columns;
        for (int column = kColumns.first; column < kColumns.past; ++column) {
            const auto kMask = masks_[kStart + column];
            if (kMask != 0) {
                const auto kBytes = braille_bytes(kMask);
                canvas.write({.column = origin.column + column, .row = origin.row + row},
                             std::string_view(kBytes), ink);
            }
        }
    }
}

Blocks::Blocks(Canvas& canvas, Point origin, Style ink)
    : canvas_(canvas), origin_(origin), ink_(ink) {}

void Blocks::gauge(int columns, double fraction) const {
    const auto   kColumns = visible(origin_.column, columns, canvas_.size().columns);
    const double kFill    = Scale{}.fraction(fraction);
    for (int column = kColumns.first; column < kColumns.past; ++column) {
        const auto kLevel = fill_level(kFill, columns, column);
        canvas_.write({.column = origin_.column + column, .row = origin_.row}, kHorizontal[kLevel],
                      ink_);
    }
}

void Blocks::sparkline(std::span<const double> samples, Scale scale) const {
    const auto kColumns = visible(origin_.column, sample_columns(samples), canvas_.size().columns);
    for (int column = kColumns.first; column < kColumns.past; ++column) {
        const double kSample = samples[column];
        const auto   kLevel =
            std::isfinite(kSample) ? 1 + std::lround(scale.fraction(kSample) * (kSteps - 1)) : 0;
        canvas_.write({.column = origin_.column + column, .row = origin_.row}, kVertical[kLevel],
                      ink_);
    }
}

void Blocks::bars(std::span<const double> samples, Scale scale, int rows) const {
    const auto kRows    = visible(origin_.row, rows, canvas_.size().rows);
    const auto kColumns = visible(origin_.column, sample_columns(samples), canvas_.size().columns);
    for (int column = kColumns.first; column < kColumns.past; ++column) {
        const double kFill = scale.fraction(samples[column]);
        for (int row = kRows.first; row < kRows.past; ++row) {
            const auto kLevel = fill_level(kFill, rows, rows - 1 - row);
            canvas_.write({.column = origin_.column + column, .row = origin_.row + row},
                          kVertical[kLevel], ink_);
        }
    }
}

}  // namespace cpptui::plot
