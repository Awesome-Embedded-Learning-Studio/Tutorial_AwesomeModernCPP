#pragma once
// Ineffective C++ 40 的修法 - 一种方式:返回 std::optional<int>，错误消息不要
// 真要错误消息的话，返回 std::expected<int, ParseError>(C++23) 或者一个 Result 结构体
#include <optional>
#include <string>

inline std::optional<int> parse_int(const std::string& s) {
    if (s.empty())
        return std::nullopt;
    int v = 0;
    for (char c : s) {
        if (c < '0' || c > '9')
            return std::nullopt;
        v = v * 10 + (c - '0');
    }
    return v;
}
