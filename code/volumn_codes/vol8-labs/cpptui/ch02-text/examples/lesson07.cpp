#include <iostream>

#include "base/utf8.hpp"

int main() {
    std::string_view s = "雪A";
    while (!s.empty()) {
        auto [value, bytes] = tui::decode(s);
        std::cout << "U+" << std::hex << static_cast<unsigned>(value) << std::dec
                  << " bytes=" << bytes << '\n';
        s.remove_prefix(bytes);
    }
}
