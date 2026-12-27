#include <cstdlib>
#include <exception>
#include <format>
#include <iostream>
#include <string>

namespace {

std::string status(int visible, int total) {
    return std::format("通道  {}/{}", visible, total);
}

}  // namespace

int main() try {
    std::cout << status(3, 4) << '\n';
    std::cout << status(1, 2) << '\n';
} catch (const std::exception& error) {
    std::cerr << "生成状态行失败：" << error.what() << '\n';
    return EXIT_FAILURE;
}
