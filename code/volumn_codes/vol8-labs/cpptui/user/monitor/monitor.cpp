#include "monitor.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "chart.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/plot.hpp"
#include "cpptui/text.hpp"
#include "telemetry.hpp"

namespace cpptui::demo {
namespace {

constexpr int   kMinColumns     = 30;
constexpr int   kMinRows        = 8;
constexpr int   kInset          = 2;
constexpr int   kGaugeRows      = 4;
constexpr int   kGaugeColumns   = 50;
constexpr int   kSidebarColumns = 68;
constexpr int   kMinPanel       = 24;
constexpr int   kMaxPanel       = 36;
constexpr int   kRoomyRows      = 24;
constexpr int   kMinTileRows    = 3;
constexpr int   kLogoColumns    = 7;
constexpr Style kTitle{.foreground = palette::kText, .background = palette::kPanel};
constexpr Style kCaption{.foreground = palette::kMuted, .background = palette::kPanel};
constexpr Style kLabels{.foreground = palette::kMuted, .background = palette::kPaper};

struct Layout {
    Rect                                     chart;
    std::array<Rect, Telemetry::kProbeCount> tiles{};
    int                                      band{};
    int                                      footer{};
    bool                                     gauges{};
};

Layout arrange(Size size) {
    const int     kMargin      = size.rows >= kRoomyRows ? 1 : 0;
    const int     kBand        = 1 + (2 * kMargin);
    const int     kFooter      = size.rows - kBand;
    const int     kBody        = kFooter - kBand;
    constexpr int kTilesHeight = kMinTileRows * static_cast<int>(Telemetry::kProbeCount);
    const bool    kGauges  = size.columns >= kGaugeColumns && kBody >= kTilesHeight + kGaugeRows;
    const int     kHeight  = kBody - (kGauges ? kGaugeRows : 0);
    const bool    kSidebar = size.columns >= kSidebarColumns && kHeight >= kTilesHeight;
    const int     kPanel   = kSidebar ? std::clamp(size.columns / 3, kMinPanel, kMaxPanel) : 0;
    const int     kLeft    = size.columns - kPanel;
    Layout        layout{
        .chart =
            {
                .left   = kInset,
                .top    = kBand + kMargin,
                .width  = kLeft - (2 * kInset),
                .height = kHeight - kMargin,
            },
        .band   = kBand,
        .footer = kFooter,
        .gauges = kGauges,
    };
    if (kSidebar) {
        int top = kBand;
        for (std::size_t i = 0; i < layout.tiles.size(); ++i) {
            const int kPast = kBand + static_cast<int>(((i + 1) * kHeight) / layout.tiles.size());
            layout.tiles[i] = {.left = kLeft, .top = top, .width = kPanel, .height = kPast - top};
            top             = kPast;
        }
    }
    return layout;
}

// 缩略图和主图显示同一时间窗，左右两端分别取第一个和最后一个样本。
std::vector<double> preview(std::span<const double> samples, int columns) {
    std::vector<double> values(static_cast<std::size_t>(columns));
    for (std::size_t i = 0; i < values.size(); ++i) {
        values[i] = samples[(i * (samples.size() - 1)) / (values.size() - 1)];
    }
    return values;
}

struct Meter {
    std::string_view title;
    std::string      value;
    double           fraction;
    Color            color;
};

void draw_meter(Canvas& canvas, Rect area, const Meter& meter) {
    const Style kInk{.foreground = meter.color, .background = palette::kPaper};
    const int   kRight = area.left + area.width;
    canvas.write({.column = area.left, .row = area.top}, meter.title, kLabels);
    canvas.write({.column = kRight - TextWidth(meter.value), .row = area.top}, meter.value, kInk);
    const Point kStart{.column = area.left, .row = area.top + 1};
    plot::Blocks(canvas, kStart, {.foreground = meter.color, .background = palette::kTrack})
        .gauge(area.width, meter.fraction);
}

void draw_help(Canvas& canvas, int footer, bool paused) {
    const auto kSize = canvas.size();
    canvas.clear_rows(footer, kSize.rows, kCaption);
    const int              kRow    = footer + ((kSize.rows - footer) / 2);
    const std::string_view kAction = paused ? "继续" : "暂停";
    if (kSize.columns < kSidebarColumns) {
        const auto kHelp = std::format("↑↓通道 ←→时窗 空格{} Q退出", kAction);
        canvas.write({.column = (kSize.columns - TextWidth(kHelp)) / 2, .row = kRow}, kHelp,
                     kTitle);
        return;
    }
    constexpr Style kCap{.foreground = palette::kMint, .background = palette::kTrack};
    constexpr std::array<std::string_view, 4>        kKeys{" ↑↓ ", " ←→ ", " Space ", " Q "};
    const std::array<std::string_view, kKeys.size()> kHints{
        "切换通道",
        "调整时间窗",
        kAction,
        "退出",
    };
    int width = 0;
    for (std::size_t i = 0; i < kKeys.size(); ++i) {
        width += TextWidth(kKeys[i]) + 1 + TextWidth(kHints[i]);
    }
    const int kGap   = (kSize.columns - width) / (static_cast<int>(kKeys.size()) + 1);
    int       column = kGap;
    for (std::size_t i = 0; i < kKeys.size(); ++i) {
        canvas.write({.column = column, .row = kRow}, kKeys[i], kCap);
        column += TextWidth(kKeys[i]) + 1;
        canvas.write({.column = column, .row = kRow}, kHints[i], kTitle);
        column += TextWidth(kHints[i]) + kGap;
    }
}

}  // namespace

Monitor::Monitor(Size size) : size_(size) {}

std::chrono::milliseconds Monitor::interval() const {
    return paused_ ? std::chrono::milliseconds::zero() : kPeriod;
}

bool Monitor::handle(Key key) {
    constexpr auto kCount = Telemetry::kProbeCount;
    if (key == Key::kUp || key == Key::kDown) {
        selected_ = (selected_ + (key == Key::kDown ? 1 : kCount - 1)) % kCount;
    } else if (key == Key::kLeft && window_ > 0) {
        --window_;
    } else if (key == Key::kRight && window_ + 1 < kWindows.size()) {
        ++window_;
    } else if (key == Key::kToggle) {
        paused_ = !paused_;
    }
    return key != Key::kQuit;
}

void Monitor::select(Point point) {
    const auto kLayout = arrange(size_);
    for (std::size_t i = 0; i < kLayout.tiles.size(); ++i) {
        if (kLayout.tiles[i].contains(point)) {
            selected_ = i;
            break;
        }
    }
}

bool Monitor::update(const Event& event) {
    if (const auto* const kKey = std::get_if<Key>(&event)) {
        return handle(*kKey);
    }
    if (const auto* const kText = std::get_if<TextInput>(&event)) {
        if (kText->text == " ") {
            return handle(Key::kToggle);
        }
        return kText->text != "q" && kText->text != "Q";
    }
    if (const auto* const kResize = std::get_if<Resize>(&event)) {
        size_ = kResize->size;
    } else if (const auto* const kPointer = std::get_if<Pointer>(&event)) {
        if (kPointer->action == PointerAction::kPress) {
            select(kPointer->position);
        }
    } else if (!paused_ && std::holds_alternative<Tick>(event)) {
        telemetry_.advance();
    }
    return true;
}

void Monitor::draw_header(Canvas& canvas, int rows) const {
    const int kRow = rows / 2;
    canvas.clear_rows(0, rows, kCaption);
    int column = kInset;
    if (size_.columns >= kSidebarColumns) {
        const auto& probe   = telemetry_.probes()[selected_];
        const auto  kValues = preview(probe.recent(kWindows[window_]), kLogoColumns);
        const Style kInk{.foreground = palette::kProbes[selected_], .background = palette::kPanel};
        plot::Blocks(canvas, {.column = column, .row = kRow}, kInk).bars(kValues, probe.scale, 1);
        column += kLogoColumns + kInset;
    }
    if (size_.columns >= kGaugeColumns) {
        constexpr auto kName = "TINY MONITOR";
        canvas.write({.column = column, .row = kRow}, kName, kTitle);
        column += TextWidth(kName) + kInset;
    }
    constexpr int kShowBoard = 80;
    if (size_.columns >= kShowBoard) {
        constexpr auto kBoard = "STM32F407  /  ";
        canvas.write({.column = column, .row = kRow}, kBoard, kCaption);
        column += TextWidth(kBoard);
    }
    canvas.write({.column = column, .row = kRow}, "模拟数据", kCaption);
    const std::string_view kStatus = paused_ ? " Ⅱ 已暂停 " : " ● 采样中 ";
    const int              kBadge  = size_.columns - kInset - TextWidth(kStatus);
    canvas.write({.column = kBadge, .row = kRow}, kStatus,
                 {
                     .foreground = paused_ ? palette::kGold : palette::kMint,
                     .background = paused_ ? 0x46332AU : 0x113D40U,
                 });
    const auto  kRate = std::format("{} Hz", kSampleRate);
    const auto  kInfo = std::format("{}   #{:06}", kRate, telemetry_.ticks());
    const auto& info =
        kBadge - kInset - TextWidth(kInfo) > column + TextWidth("模拟数据") ? kInfo : kRate;
    canvas.write({.column = kBadge - kInset - TextWidth(info), .row = kRow}, info, kTitle);
}

void Monitor::draw_probe(Canvas& canvas, Rect area, std::size_t index) const {
    const auto& probe     = telemetry_.probes()[index];
    const bool  kSelected = index == selected_;
    const Color kBack     = kSelected ? palette::kSelected : palette::kPanel;
    const Style kInk{.foreground = palette::kProbes[index], .background = kBack};
    const Style kLabel{
        .foreground = kSelected ? palette::kText : palette::kMuted,
        .background = kBack,
    };
    const auto kBlank = std::string(static_cast<std::size_t>(area.width), ' ');
    for (int row = area.top; row < area.top + area.height; ++row) {
        canvas.write({.column = area.left, .row = row}, kBlank, kLabel);
        if (kSelected) {
            canvas.write({.column = area.left, .row = row}, "▌", kInk);
        }
    }
    const Rect kBody  = area.inset(kInset, 0);
    const int  kTop   = kBody.top + ((kBody.height - 2) / 2);
    const auto kValue = Reading(probe, probe.samples.back());
    canvas.write({.column = kBody.left, .row = kTop}, probe.label, kLabel);
    canvas.write({.column = kBody.left + kBody.width - TextWidth(kValue), .row = kTop}, kValue,
                 kInk);
    const auto kTrend = preview(probe.recent(kWindows[window_]), kBody.width);
    plot::Blocks(canvas, {.column = kBody.left, .row = kTop + 1}, kInk)
        .sparkline(kTrend, probe.scale);
}

void Monitor::draw_gauges(Canvas& canvas, int row) const {
    constexpr double kPercent = 100.0;
    const double     kCpu     = telemetry_.load();
    const int        kUsed    = telemetry_.used_kib();
    const int        kHalf    = size_.columns / 2;
    const Rect       kLeft{.left = kInset, .top = row, .width = kHalf - (2 * kInset), .height = 2};
    const Rect       kRight{
        .left   = kHalf + kInset,
        .top    = row,
        .width  = size_.columns - kHalf - (2 * kInset),
        .height = 2,
    };
    draw_meter(canvas, kLeft,
               {
                   .title    = "CPU 负载",
                   .value    = std::format("{:.1f} %", kCpu * kPercent),
                   .fraction = kCpu,
                   .color    = palette::kSky,
               });
    draw_meter(canvas, kRight,
               {
                   .title    = "SRAM",
                   .value    = std::format("{} / {} KiB", kUsed, kRamKib),
                   .fraction = static_cast<double>(kUsed) / kRamKib,
                   .color    = palette::kIris,
               });
}

Canvas Monitor::frame() const {
    Canvas canvas(size_, kLabels);
    if (size_.columns < kMinColumns || size_.rows < kMinRows) {
        canvas.write({}, std::format("Q 退出  模拟数据  请放大至 {}×{}", kMinColumns, kMinRows),
                     kLabels);
        return canvas;
    }
    const auto kLayout = arrange(size_);
    draw_header(canvas, kLayout.band);
    const Chart kChart{
        .probe   = telemetry_.probes()[selected_],
        .seconds = kWindows[window_],
        .color   = palette::kProbes[selected_],
    };
    kChart.draw(canvas, kLayout.chart);
    for (std::size_t i = 0; i < kLayout.tiles.size(); ++i) {
        if (!kLayout.tiles[i].empty()) {
            draw_probe(canvas, kLayout.tiles[i], i);
        }
    }
    if (kLayout.gauges) {
        draw_gauges(canvas, kLayout.footer - kGaugeRows + 1);
    }
    draw_help(canvas, kLayout.footer, paused_);
    return canvas;
}

}  // namespace cpptui::demo
