#include <fmt/format.h>

#include <iostream>
#include <string>

int main() {
    const std::string name = "世界";
    std::cout << fmt::format("你好，{}！", name) << '\n';
    return 0;
}
