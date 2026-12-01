#include <fmt/format.h>

#include <iostream>

int main() {
    const int version = FMT_VERSION;
    std::cout << fmt::format("你好，{}！FMT_VERSION 是 {}。", "世界", version) << '\n';
    return 0;
}
