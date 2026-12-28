#pragma once

#ifdef _WIN32
#    include <windows.h>
#else
#    include <termios.h>
#endif

#include <chrono>
#include <optional>
#include <string_view>

#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/terminal.hpp"
#include "decoder.hpp"

namespace cpptui {

// 操作系统头文件只在库内使用，终端状态和恢复责任始终一起移动。
class Terminal::State {
public:
    using Clock = std::chrono::steady_clock;

    State() = default;
    ~State();
    State(const State&)            = delete;
    State& operator=(const State&) = delete;
    State(State&&)                 = delete;
    State& operator=(State&&)      = delete;

    bool                 start();
    [[nodiscard]] Size   size() const;
    std::optional<Event> next(Clock::time_point deadline);
    [[nodiscard]] bool   write(std::string_view bytes) const;

private:
    bool configure();
    void restore() const;
    bool active_{};
#ifdef _WIN32
    HANDLE                       input_  = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE                       output_ = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD                        saved_input_{};
    DWORD                        saved_output_{};
    UINT                         saved_code_page_{};
    bool                         left_down_{};
    Utf16Input                   characters_;
    std::optional<Event>         key(const KEY_EVENT_RECORD& record);
    std::optional<PointerAction> mouse_action(const MOUSE_EVENT_RECORD& record);
#else
    termios           saved_{};
    Size              last_size_;
    Decoder           decoder_;
    Clock::time_point sequence_deadline_ = Clock::time_point::max();
    bool              poll_input(std::chrono::milliseconds wait);
#endif
};

}  // namespace cpptui
