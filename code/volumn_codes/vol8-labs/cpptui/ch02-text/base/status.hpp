#pragma once
#include <string>

inline std::string status(int visible, int total) {
    return "通道  " + std::to_string(visible) + '/' + std::to_string(total);
}
