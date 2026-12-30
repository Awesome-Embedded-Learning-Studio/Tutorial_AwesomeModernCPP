#pragma once
// Ineffective C++ 34 的修法 - 直接造
#include <string>

struct Config {
    int timeout = 30;
    std::string name;
};
