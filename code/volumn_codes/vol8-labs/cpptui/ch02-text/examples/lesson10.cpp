#include <iostream>

#include "base/text.hpp"

int main() {
    std::cout << "12345678|\n";
    for (std::string_view s : {"A中B", "e\u0301", "\U0001f642", "·", "\u2764\ufe0f"}) {
        auto w = tui::width(s);
        std::cout << s << std::string(w < 8 ? 8 - w : 0, ' ') << "| " << w << '\n';
    }
}
