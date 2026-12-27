#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <optional>
#include <string_view>
#include <sys/ioctl.h>
#include <sys/poll.h>

// 只有 sys/ioctl.h 选择了 Linux 的通用请求编号时，才能使用这份定义。
#ifdef __ASM_GENERIC_IOCTLS_H
#    include <asm-generic/ioctls.h>
#endif

#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/terminal.hpp"
#include "state.hpp"

namespace cpptui {
namespace {

using std::chrono::milliseconds;

// 定期检查尺寸，无需占用整个进程的 SIGWINCH 处理函数。
constexpr milliseconds kResizeInterval{100};
constexpr milliseconds kEscapeDelay{35};
constexpr milliseconds kSequenceDelay{100};
constexpr std::size_t  kInputCapacity = 256;

std::optional<Size> query_size() {
    winsize window{};
    while (ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) != 0) {
        if (errno != EINTR) {
            return std::nullopt;
        }
    }
    return Size{.columns = window.ws_col, .rows = window.ws_row};
}

}  // namespace

bool Terminal::State::configure() {
    const auto kInitialSize = query_size();
    if (!kInitialSize || isatty(STDOUT_FILENO) == 0 || tcgetattr(STDIN_FILENO, &saved_) != 0) {
        return false;
    }
    last_size_  = *kInitialSize;
    termios raw = saved_;
    cfmakeraw(&raw);
    return tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0;
}

void Terminal::State::restore() const {
    while (tcsetattr(STDIN_FILENO, TCSANOW, &saved_) != 0 && errno == EINTR) {
    }
}

Size Terminal::State::size() const {
    return query_size().value_or(last_size_);
}

// 超时和可重试的中断都交还外层重新计算剩余时间，只有 EOF 或错误才结束等待。
bool Terminal::State::poll_input(milliseconds wait) {
    pollfd    input{.fd = STDIN_FILENO, .events = POLLIN, .revents = 0};
    const int kStatus = poll(&input, 1, static_cast<int>(wait.count()));
    if (kStatus == 0 || (kStatus < 0 && errno == EINTR)) {
        return true;
    }
    if (kStatus < 0 || (static_cast<unsigned>(input.revents) & POLLIN) == 0) {
        return false;
    }
    std::array<char, kInputCapacity> buffer{};
    const auto                       kCount = read(STDIN_FILENO, buffer.data(), buffer.size());
    if (kCount <= 0) {
        return kCount < 0 && (errno == EINTR || errno == EAGAIN);
    }
    decoder_.push({buffer.data(), static_cast<std::size_t>(kCount)});
    if (decoder_.pending_sequence()) {
        const auto kDelay  = decoder_.pending_escape() ? kEscapeDelay : kSequenceDelay;
        sequence_deadline_ = Clock::now() + kDelay;
    } else {
        sequence_deadline_ = Clock::time_point::max();
    }
    return true;
}

std::optional<Event> Terminal::State::next(Clock::time_point deadline) {
    bool polled = false;
    for (;;) {
        const auto kNow = Clock::now();
        if (kNow >= sequence_deadline_) {
            decoder_.expire_sequence();
            sequence_deadline_ = Clock::time_point::max();
        }
        if (auto event = decoder_.pop()) {
            return event;
        }
        const auto kSize = query_size();
        if (!kSize) {
            return std::nullopt;
        }
        if (*kSize != last_size_) {
            last_size_ = *kSize;
            return Resize{.size = last_size_};
        }
        // 即使超时为零也要检查一次内核输入队列。动画帧到期不能截断转义序列。
        if (polled && kNow >= deadline) {
            return Tick{};
        }
        const auto kWake = std::min({deadline, sequence_deadline_, kNow + kResizeInterval});
        const auto kWait = std::chrono::ceil<milliseconds>(std::max(kWake, kNow) - kNow);
        if (!poll_input(kWait)) {
            return std::nullopt;
        }
        polled = true;
    }
}

bool Terminal::State::write(std::string_view bytes) const {
    while (!bytes.empty()) {
        const auto kCount = ::write(STDOUT_FILENO, bytes.data(), bytes.size());
        if (kCount < 0 && errno == EINTR) {
            continue;
        }
        if (kCount <= 0) {
            return false;
        }
        bytes.remove_prefix(static_cast<std::size_t>(kCount));
    }
    return true;
}

}  // namespace cpptui
