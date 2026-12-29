#pragma once
#include <termios.h>
#include <unistd.h>

#include <cerrno>
#include <expected>
#include <iostream>
#include <memory>

namespace tui {
class Session {
    termios saved_{};
    bool    active_ = false;
    Session()       = default;

public:
    Session(const Session&)            = delete;
    Session& operator=(const Session&) = delete;

    static std::expected<std::unique_ptr<Session>, const char*> open() {
        std::unique_ptr<Session> owner(new Session);
        if (!isatty(1) || tcgetattr(0, &owner->saved_) != 0)
            return std::unexpected("需要交互终端");
        auto raw = owner->saved_;
        cfmakeraw(&raw);
        if (tcsetattr(0, TCSANOW, &raw) != 0)
            return std::unexpected("无法改变终端模式");
        owner->active_ = true;
        std::cout << "\x1b[?1049h\x1b[?25l\x1b[?7l" << std::flush;
        if (!std::cout)
            return std::unexpected("无法写入终端");
        return owner;
    }

    ~Session() {
        if (!active_)
            return;
        std::cout << "\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l" << std::flush;
        while (tcsetattr(0, TCSANOW, &saved_) != 0 && errno == EINTR) {
        }
    }
};
}  // namespace tui
