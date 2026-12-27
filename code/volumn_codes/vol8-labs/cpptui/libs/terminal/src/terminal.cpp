#include "cpptui/terminal.hpp"

#include <algorithm>
#include <chrono>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "state.hpp"

namespace cpptui {
namespace {

// Win32 通过 ReadConsoleInputW 收鼠标事件，无需在 VT 字节流中开启鼠标报告。
#ifdef _WIN32
constexpr std::string_view kEnableMouse{};
constexpr std::string_view kDisableMouse{};
#else
// 先启用按键拖动，再请求无按键移动。只支持前者的终端仍能拖动。
constexpr std::string_view kEnableMouse  = "\x1b[?1002h\x1b[?1003h\x1b[?1006h";
constexpr std::string_view kDisableMouse = "\x1b[?1006l\x1b[?1003l\x1b[?1002l";
#endif
constexpr std::string_view kEnterScreen = "\x1b[?1049h\x1b[?25l\x1b[?7l";
constexpr std::string_view kLeaveScreen = "\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l";

}  // namespace

bool Terminal::State::start() {
    // 即使只写出了一部分字节也可能改变终端，所以先让析构函数接管清理。
    active_ = configure();
    return active_ && write(kEnterScreen) && write(kEnableMouse);
}

Terminal::State::~State() {
    if (active_) {
        static_cast<void>(write(kDisableMouse));
        static_cast<void>(write(kLeaveScreen));
        restore();
    }
}

Terminal::Terminal(std::unique_ptr<State> state) : state_(std::move(state)) {}
Terminal::~Terminal()                              = default;
Terminal::Terminal(Terminal&&) noexcept            = default;
Terminal& Terminal::operator=(Terminal&&) noexcept = default;

std::expected<Terminal, std::string> Terminal::open() {
    auto state = std::make_unique<State>();
    if (!state->start()) {
        return std::unexpected(
            "Cannot open terminal. Run in an interactive terminal with VT support.");
    }
    return Terminal(std::move(state));
}

Size Terminal::size() const {
    return state_ ? state_->size() : Size{};
}

std::optional<Event> Terminal::next() {
    return state_ ? state_->next(State::Clock::time_point::max()) : std::nullopt;
}

std::optional<Event> Terminal::next(std::chrono::milliseconds timeout) {
    using std::chrono::milliseconds;
    const auto kNow   = State::Clock::now();
    const auto kMax   = State::Clock::time_point::max();
    const auto kLimit = std::chrono::duration_cast<milliseconds>(kMax - kNow);
    // 无效输入和系统中断不能重新开始计时，两个后端都使用同一绝对截止时间。
    const auto kDeadline =
        timeout >= kLimit ? kMax : kNow + std::max(timeout, milliseconds::zero());
    return state_ ? state_->next(kDeadline) : std::nullopt;
}

bool Terminal::write(std::string_view bytes) {
    return state_ && state_->write(bytes);
}

}  // namespace cpptui
