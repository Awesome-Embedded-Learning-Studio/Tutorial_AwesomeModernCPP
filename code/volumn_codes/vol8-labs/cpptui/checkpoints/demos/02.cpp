#include <iostream>
#include <string_view>

#include "cpptui/text.hpp"

namespace {

void measure(std::string_view text) {
    std::cout << text << "：" << text.size() << " 字节，" << cpptui::TextWidth(text) << " 列\n";
}

}  // namespace

int main() {
    measure("A中B");
    std::cout << "组合音标 ";
    measure("e\u0301");
}
