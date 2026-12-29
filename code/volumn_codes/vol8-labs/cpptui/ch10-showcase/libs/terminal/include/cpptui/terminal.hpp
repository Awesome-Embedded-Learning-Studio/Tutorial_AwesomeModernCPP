#pragma once

#include <chrono>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"

namespace cpptui {

/// 会话独占终端模式和备用屏，移动对象时一并移交恢复责任。
class Terminal {
public:
    static std::expected<Terminal, std::string> open();
    ~Terminal();
    Terminal(const Terminal&)            = delete;
    Terminal& operator=(const Terminal&) = delete;
    Terminal(Terminal&&) noexcept;
    Terminal& operator=(Terminal&&) noexcept;

    [[nodiscard]] Size   size() const;
    /// 等到输入或窗口变化。只有输入结束或终端出错时才返回空值。
    std::optional<Event> next();
    /// 等待超时返回 Tick。传入零可立即查看是否已有事件。
    std::optional<Event> next(std::chrono::milliseconds timeout);
    bool                 write(std::string_view bytes);

private:
    class State;
    explicit Terminal(std::unique_ptr<State> state);
    std::unique_ptr<State> state_;
};

}  // namespace cpptui
