#pragma once

#include <cstddef>
#include <deque>
#include <optional>
#include <string>
#include <string_view>

#include "cpptui/event.hpp"

namespace cpptui {

// 两种控制台都按码点产生文本事件，字素边界交给编辑器处理。
class Utf8Input {
public:
    std::optional<Event> push(unsigned char byte);

private:
    char32_t    value_{};
    char32_t    minimum_{};
    std::size_t remaining_{};
};

class Utf16Input {
public:
    std::optional<Event> push(char16_t unit);

private:
    char16_t high_{};
};

class Decoder {
public:
    void                 push(std::string_view bytes);
    std::optional<Event> pop();
    [[nodiscard]] bool   pending_escape() const;
    [[nodiscard]] bool   pending_sequence() const;
    void                 expire_sequence();

private:
    void              consume(char byte);
    Utf8Input         characters_;
    std::string       sequence_;
    std::deque<Event> ready_;
};

}  // namespace cpptui
