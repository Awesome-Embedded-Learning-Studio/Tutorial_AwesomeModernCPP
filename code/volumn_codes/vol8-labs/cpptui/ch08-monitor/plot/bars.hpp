#pragma once
#include <algorithm>
#include <span>
#include <string>
#include <string_view>

namespace tui {
inline std::string bars(std::span<const int> data, int low, int high) {
    constexpr std::string_view levels[] = {"▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
    std::string                result;
    if (low >= high)
        return result;
    for (int v : data) {
        auto height = std::clamp(v, low, high) - static_cast<long long>(low);
        result += levels[height * 7 / (static_cast<long long>(high) - low)];
    }
    return result;
}
}  // namespace tui
