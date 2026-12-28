#include "cpptui/app.hpp"

#include <charconv>
#include <chrono>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/terminal.hpp"

namespace cpptui::detail {
namespace {

using Clock                    = std::chrono::steady_clock;
using Milliseconds             = std::chrono::milliseconds;
constexpr int  kMaxPreviewSide = 512;
constexpr auto kUsage          = "usage: program [--plain | --ansi] [columns rows]";

int dimension(std::string_view input) {
    int               value{};
    const auto* const kBegin  = input.data();
    const auto* const kEnd    = kBegin + input.size();
    const auto        kResult = std::from_chars(kBegin, kEnd, value);
    if (kResult.ec != std::errc{} || kResult.ptr != kEnd || value <= 0 || value > kMaxPreviewSide) {
        throw std::invalid_argument(kUsage);
    }
    return value;
}

}  // namespace

Driver::Driver(std::span<char* const> args, Size preview) : size_(preview) {
    constexpr auto kModeOnly = 2U;
    constexpr auto kWithSize = 4U;
    if (args.size() <= 1) {
        auto session = Terminal::open();
        if (!session) {
            throw std::runtime_error(session.error() + " (try --plain for a snapshot)");
        }
        terminal_.emplace(std::move(*session));
        size_ = terminal_->size();
        return;
    }
    const std::string_view kMode = args[1];
    plain_                       = kMode == "--plain";
    if ((!plain_ && kMode != "--ansi") || (args.size() != kModeOnly && args.size() != kWithSize)) {
        throw std::invalid_argument(kUsage);
    }
    if (args.size() == kWithSize) {
        size_ = {.columns = dimension(args[2]), .rows = dimension(args[3])};
    }
}

Size Driver::size() const {
    return size_;
}

bool Driver::present(Canvas frame) {
    const auto kBytes = plain_ ? frame.plain_text() : renderer_.render(std::move(frame));
    if (!terminal_) {
        std::cout << kBytes;
        if (!std::cout) {
            throw std::runtime_error("Cannot write snapshot");
        }
        return false;
    }
    if (!kBytes.empty() && !terminal_->write(kBytes)) {
        throw std::runtime_error("Cannot update terminal");
    }
    return true;
}

std::optional<Event> Driver::next(Milliseconds interval) {
    if (!terminal_) {
        return std::nullopt;
    }
    const auto kNow = Clock::now();
    if (interval != interval_) {
        interval_ = interval;
        deadline_ = kNow + interval_;
    }
    if (interval_ <= Milliseconds::zero()) {
        return terminal_->next();
    }
    // A stream of pointer events must not keep postponing the next animation frame.
    if (kNow >= deadline_ && !just_ticked_) {
        deadline_    = kNow + interval_;
        just_ticked_ = true;
        return Tick{};
    }
    // Conversely, even a slow frame must leave a chance to read the quit key.
    const auto kWait =
        kNow < deadline_ ? std::chrono::ceil<Milliseconds>(deadline_ - kNow) : Milliseconds::zero();
    auto event   = terminal_->next(kWait);
    just_ticked_ = event && std::holds_alternative<Tick>(*event);
    if (just_ticked_) {
        deadline_ = Clock::now() + interval_;
    }
    return event;
}

}  // namespace cpptui::detail
