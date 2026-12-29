#include "scope.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <variant>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/icon.hpp"
#include "cpptui/text.hpp"
#include "cpptui/theme.hpp"
#include "waveform.hpp"

namespace cpptui::demo {
namespace {

constexpr int kDefaultSplit = 22;
constexpr int kMinLabels    = 13;
constexpr int kInset        = 2;
constexpr int kTraceOffset  = 1 + kInset;
constexpr int kTraceMargin  = kTraceOffset + kInset + 1;  // Include the trailing edge of CS.
constexpr int kTraceMinimum = (kSampleBits * kMinBitColumns) + kTraceMargin;
constexpr int kAxisRow      = Icon::kHeight + 1;
constexpr int kFirstRow     = kAxisRow + 1;
constexpr int kFooterRows   = 3;
constexpr int kRowsPerTrace = 2;
constexpr int kMinRows =
    kFirstRow + (kRowsPerTrace * static_cast<int>(kChannels.size())) + kFooterRows;
constexpr int              kMinColumns  = kMinLabels + kTraceMinimum;
constexpr int              kLabelColumn = kInset + 4;  // Reserve "[x] ".
constexpr int              kTitleColumn = kInset + Icon::kSide + kInset;
constexpr auto             kTitleRow    = 1;
constexpr auto             kSubtitleRow = kTitleRow + 1;
constexpr std::string_view kFullHelp    = "↑↓ 选择   Space 开关   ←→ 移动分隔线   T 配色   Q 退出";
constexpr std::string_view kSmallHelp   = "↑↓ 选择  Space 开关  ←→ 拖动  T 换色  Q";

static_assert(kChannels.size() <= kLagoon.traces.size());

constexpr Icon kChip({
    0b00101000,
    0b01111110,
    0b11000011,
    0b01011010,
    0b11011011,
    0b01000010,
    0b01111110,
    0b00010100,
});

bool fits(Size size) {
    return size.columns >= kMinColumns && size.rows >= kMinRows;
}

}  // namespace

Scope::Scope(Size size) : splitter_(kDefaultSplit) {
    enabled_.fill(true);
    arrange(size);
}

void Scope::arrange(Size size) {
    size_ = size;
    if (!fits(size)) {
        splitter_.arrange({});
        return;
    }
    splitter_.arrange({
        .left      = kMinLabels,
        .right     = size.columns - kTraceMinimum,
        .first_row = kAxisRow,
        .past_row  = size.rows - kFooterRows,
    });
}

int Scope::row_start(std::size_t index) const {
    const auto kHeight = static_cast<std::size_t>(size_.rows - kFooterRows - kFirstRow);
    return kFirstRow + static_cast<int>((index * kHeight) / kChannels.size());
}

bool Scope::update(const Event& event) {
    return std::visit([this](const auto& input) { return handle(input); }, event);
}

bool Scope::handle(Tick /*tick*/) {
    return true;
}

bool Scope::handle(const TextInput& input) {
    if (input.text == " ") {
        return handle(Key::kToggle);
    }
    if (input.text == "t" || input.text == "T") {
        return handle(Key::kTheme);
    }
    return input.text != "q" && input.text != "Q";
}

bool Scope::handle(Resize resize) {
    arrange(resize.size);
    return true;
}

bool Scope::handle(Key key) {
    switch (key) {
    case Key::kQuit:
        return false;
    case Key::kCancel:
        splitter_.cancel();
        break;
    case Key::kLeft:
    case Key::kRight:
        if (fits(size_)) {
            splitter_.move_to(splitter_.column() + (key == Key::kLeft ? -1 : 1));
        }
        break;
    case Key::kDown:
        focus_ = (focus_ + 1) % kChannels.size();
        break;
    case Key::kUp:
        focus_ = (focus_ + kChannels.size() - 1) % kChannels.size();
        break;
    case Key::kToggle:
        enabled_[focus_] = !enabled_[focus_];
        break;
    case Key::kTheme:
        theme_ = (theme_ + 1) % kThemes.size();
        break;
    default:
        break;
    }
    return true;
}

bool Scope::handle(Pointer pointer) {
    if (!fits(size_) || splitter_.handle(pointer)) {
        return true;
    }
    const auto kPoint = pointer.position;
    if (pointer.action == PointerAction::kPress && kPoint.column >= 0 &&
        kPoint.column < splitter_.column()) {
        for (std::size_t i = 0; i < kChannels.size(); ++i) {
            if (kPoint.row >= row_start(i) && kPoint.row < row_start(i + 1)) {
                focus_ = i;
                return handle(Key::kToggle);
            }
        }
    }
    return true;
}

void Scope::draw_chrome(Canvas& canvas) const {
    const auto& theme = kThemes[theme_];
    const Style kBright{.foreground = theme.text, .background = theme.panel};
    const Style kSoft{.foreground = theme.muted, .background = theme.panel};
    const Style kAccent{.foreground = theme.traces.front(), .background = theme.panel};
    canvas.clear_rows(0, Icon::kHeight, kBright);
    kChip.draw(canvas, {.column = kInset}, kAccent);
    canvas.write({.column = kTitleColumn, .row = kTitleRow}, "TINY SCOPE", kBright);
    canvas.write({.column = kTitleColumn, .row = kSubtitleRow}, "STM32F407  /  SPI1", kSoft);
    const int kBadge = size_.columns - kInset - TextWidth(theme.name);
    canvas.write({.column = kBadge, .row = kTitleRow}, theme.name, kAccent);
    canvas.write({.column = kBadge, .row = kSubtitleRow}, "模拟", kSoft);

    const int kFooter = size_.rows - kFooterRows;
    canvas.clear_rows(kFooter, size_.rows, kSoft);
    const auto kHelp =
        size_.columns >= TextWidth(kFullHelp) + (2 * kInset) ? kFullHelp : kSmallHelp;
    canvas.write({.column = kInset, .row = kFooter + 1},
                 splitter_.dragging() ? "拖动中   松开鼠标确认   Esc 撤销" : kHelp, kBright);
}

void Scope::draw_channel(Canvas& canvas, std::size_t index) const {
    const auto& theme    = kThemes[theme_];
    const auto& channel  = kChannels[index];
    const bool  kFocused = index == focus_;
    const Color kBack    = kFocused ? theme.selected : theme.paper;
    const Style kInk{
        .foreground = enabled_[index] ? theme.traces[index] : theme.muted,
        .background = kBack,
    };
    const Style kSoft{.foreground = theme.muted, .background = kBack};
    const int   kStart = row_start(index);
    const int   kEnd   = row_start(index + 1);
    const int   kTop   = kStart + ((kEnd - kStart - kRowsPerTrace) / 2);
    if (kFocused) {
        canvas.clear_rows(kStart, kEnd, kSoft);
        for (int row = kStart; row < kEnd; ++row) {
            canvas.write({.row = row}, "▌", kInk);
        }
    }
    canvas.write({.column = kInset, .row = kTop}, enabled_[index] ? "[x]" : "[ ]", kInk);
    const int kBudget = splitter_.column() - kLabelColumn - 1;
    canvas.write({.column = kLabelColumn, .row = kTop}, channel.name, kInk, kBudget);
    const auto kInfo = channel.signal == Signal::kData
                           ? std::format("{}  0x{:02X}", channel.pin, channel.sample)
                           : std::string(channel.pin);
    // A truncated hexadecimal value would describe a different signal.
    canvas.write({.column = kLabelColumn, .row = kTop + 1},
                 TextWidth(kInfo) <= kBudget ? std::string_view(kInfo) : channel.pin, kSoft,
                 kBudget);

    const int kLeft = splitter_.column() + kTraceOffset;
    if (!enabled_[index]) {
        canvas.write({.column = kLeft, .row = kTop}, "· · ·  通道已关闭", kSoft);
        return;
    }
    const auto kWave = Trace(channel, size_.columns - splitter_.column() - kTraceMargin);
    canvas.write({.column = kLeft, .row = kTop}, kWave.high, kInk);
    canvas.write({.column = kLeft, .row = kTop + 1}, kWave.low, kInk);
}

Canvas Scope::frame() const {
    const auto& theme = kThemes[theme_];
    const Style kSoft{.foreground = theme.muted, .background = theme.paper};
    Canvas      canvas(size_, kSoft);
    if (!fits(size_)) {
        canvas.write({}, std::format("Q 退出  请放大至 {}×{}", kMinColumns, kMinRows), kSoft);
        return canvas;
    }
    draw_chrome(canvas);
    const int  kSplit = splitter_.column();
    const auto kCount = std::ranges::count(enabled_, true);
    canvas.write({.column = kInset, .row = kAxisRow},
                 std::format("通道  {}/{}", kCount, enabled_.size()), kSoft);
    for (int bit = 0; bit < kSampleBits; ++bit) {
        const int kOffset = BitStart(bit, size_.columns - kSplit - kTraceMargin);
        canvas.write({.column = kSplit + kTraceOffset + kOffset, .row = kAxisRow},
                     std::format("╷{}", kSampleBits - 1 - bit), kSoft);
    }
    for (std::size_t i = 0; i < kChannels.size(); ++i) {
        draw_channel(canvas, i);
    }
    const Style kBar{
        .foreground = splitter_.dragging() ? theme.traces.front() : theme.divider,
        .background = theme.paper,
    };
    for (int row = kAxisRow; row < size_.rows - kFooterRows; ++row) {
        canvas.write({.column = kSplit, .row = row}, splitter_.dragging() ? "┃" : "│", kBar);
    }
    return canvas;
}

}  // namespace cpptui::demo
