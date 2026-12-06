#include <cstdlib>
#include <iostream>
#include <string>

namespace {

constexpr std::size_t kMaxNameLength = 32;

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "用法：greet <名字>\n";
        return 1;
    }

    const std::string name = argv[1];
    if (name.size() > kMaxNameLength) {
        std::cerr << "名字太长：最多 " << kMaxNameLength << " 个字符\n";
        return 1;
    }

    const char* no_color = std::getenv("NO_COLOR");
    const bool use_color = no_color == nullptr || no_color[0] == '\0';

    if (use_color) {
        std::cout << "\033[32m你好，\033[0m\033[1m" << name << "\033[0m！\n";
    } else {
        std::cout << "你好，" << name << "！\n";
    }
    return 0;
}
