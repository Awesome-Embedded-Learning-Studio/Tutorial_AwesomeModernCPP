#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <limits>
#include <optional>
#include <string_view>

#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/terminal.hpp"
#include "decoder.hpp"
#include "state.hpp"

namespace cpptui {
namespace {

using Clock = std::chrono::steady_clock;

DWORD wait_time(Clock::time_point deadline) {
    if (deadline == Clock::time_point::max()) {
        return INFINITE;
    }
    using std::chrono::milliseconds;
    constexpr milliseconds kLongestWait{INFINITE - 1U};
    const auto             kWait = std::chrono::ceil<milliseconds>(deadline - Clock::now());
    return static_cast<DWORD>(std::clamp(kWait, milliseconds::zero(), kLongestWait).count());
}

std::optional<Event> pointer_event(HANDLE output, COORD position, PointerAction action) {
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (GetConsoleScreenBufferInfo(output, &info) == FALSE) {
        return std::nullopt;
    }
    // 鼠标记录相对于缓冲区，应用则使用可见窗口内的坐标。
    const Point kPosition{
        .column = position.X - info.srWindow.Left,
        .row    = position.Y - info.srWindow.Top,
    };
    return Pointer{.action = action, .position = kPosition};
}

}  // namespace

bool Terminal::State::configure() {
    saved_code_page_ = GetConsoleOutputCP();
    if (saved_code_page_ == 0 || GetConsoleMode(input_, &saved_input_) == FALSE ||
        GetConsoleMode(output_, &saved_output_) == FALSE) {
        return false;
    }
    // 快速编辑会截获拖动。关闭系统按键处理后，Ctrl+C 才会作为键盘记录到达。
    constexpr DWORD kInputMode = ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT | ENABLE_MOUSE_INPUT;
    constexpr DWORD kWrap      = ENABLE_WRAP_AT_EOL_OUTPUT;
    const DWORD     kOutputMode =
        (saved_output_ | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING) & ~kWrap;
    if (SetConsoleMode(input_, kInputMode) == FALSE ||
        SetConsoleMode(output_, kOutputMode) == FALSE || SetConsoleOutputCP(CP_UTF8) == FALSE) {
        restore();
        return false;
    }
    return true;
}

void Terminal::State::restore() const {
    SetConsoleOutputCP(saved_code_page_);
    SetConsoleMode(output_, saved_output_);
    SetConsoleMode(input_, saved_input_);
}

Size Terminal::State::size() const {
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (GetConsoleScreenBufferInfo(output_, &info) == FALSE) {
        return {};
    }
    const auto& window = info.srWindow;
    return {.columns = window.Right - window.Left + 1, .rows = window.Bottom - window.Top + 1};
}

std::optional<Event> Terminal::State::key(const KEY_EVENT_RECORD& record) {
    // 控制台把增补平面的字符拆成两条记录。未配对的高代理项不能跨越导航键。
    if (record.uChar.UnicodeChar == 0) {
        characters_ = {};
    }
    switch (record.wVirtualKeyCode) {
    case VK_UP:
        return Key::kUp;
    case VK_DOWN:
        return Key::kDown;
    case VK_LEFT:
        return Key::kLeft;
    case VK_RIGHT:
        return Key::kRight;
    case VK_HOME:
        return Key::kHome;
    case VK_END:
        return Key::kEnd;
    case VK_DELETE:
        return Key::kDelete;
    case VK_PRIOR:
        return Key::kPageUp;
    case VK_NEXT:
        return Key::kPageDown;
    case VK_F2:
        return Key::kTheme;
    case VK_TAB:
        characters_ = {};
        return (record.dwControlKeyState & SHIFT_PRESSED) != 0 ? Key::kBackTab : Key::kTab;
    default:
        return characters_.push(static_cast<char16_t>(record.uChar.UnicodeChar));
    }
}

std::optional<PointerAction> Terminal::State::mouse_action(const MOUSE_EVENT_RECORD& record) {
    if (record.dwEventFlags == MOUSE_WHEELED) {
        const auto kDelta = static_cast<SHORT>(HIWORD(record.dwButtonState));
        return kDelta > 0 ? PointerAction::kScrollUp : PointerAction::kScrollDown;
    }
    const bool kPressed = (record.dwButtonState & FROM_LEFT_1ST_BUTTON_PRESSED) != 0;
    if (kPressed != left_down_) {
        left_down_ = kPressed;
        return kPressed ? PointerAction::kPress : PointerAction::kRelease;
    }
    if (record.dwEventFlags == MOUSE_MOVED && (kPressed || record.dwButtonState == 0)) {
        return kPressed ? PointerAction::kMove : PointerAction::kHover;
    }
    return std::nullopt;
}

std::optional<Event> Terminal::State::next(Clock::time_point deadline) {
    INPUT_RECORD record{};
    DWORD        count{};
    // 零等待也要越过队首的抬键记录，但不追逐检查开始后才到达的无关记录。
    const bool   kProbe = Clock::now() >= deadline;
    DWORD        pending{};
    if (kProbe && GetNumberOfConsoleInputEvents(input_, &pending) == FALSE) {
        return std::nullopt;
    }
    while (kProbe ? pending != 0 : Clock::now() < deadline) {
        if (kProbe) {
            --pending;
        }
        const auto kStatus = WaitForSingleObject(input_, wait_time(deadline));
        if (kStatus == WAIT_TIMEOUT) {
            continue;
        }
        if (kStatus != WAIT_OBJECT_0 || ReadConsoleInputW(input_, &record, 1, &count) == FALSE ||
            count == 0) {
            return std::nullopt;
        }
        if (record.EventType == WINDOW_BUFFER_SIZE_EVENT) {
            return Resize{.size = size()};
        }
        if (record.EventType == KEY_EVENT && record.Event.KeyEvent.bKeyDown != FALSE) {
            if (auto event = key(record.Event.KeyEvent)) {
                return event;
            }
        }
        if (record.EventType == MOUSE_EVENT) {
            const auto& mouse = record.Event.MouseEvent;
            if (const auto kAction = mouse_action(mouse)) {
                return pointer_event(output_, mouse.dwMousePosition, *kAction);
            }
        }
    }
    return Tick{};
}

bool Terminal::State::write(std::string_view bytes) const {
    constexpr auto kMaxWrite = std::numeric_limits<DWORD>::max();
    while (!bytes.empty()) {
        const auto kLength = static_cast<DWORD>(std::min<std::size_t>(bytes.size(), kMaxWrite));
        DWORD      count{};
        const auto* const kData = bytes.data();
        if (WriteFile(output_, kData, kLength, &count, nullptr) == FALSE || count == 0) {
            return false;
        }
        bytes.remove_prefix(count);
    }
    return true;
}

}  // namespace cpptui
