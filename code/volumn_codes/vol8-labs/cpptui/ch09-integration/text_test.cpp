#include "base/text.hpp"

#include <iostream>

int main() {
    for (auto [text, expected] :
         {tui::Glyph{"A中B", 4}, {"e\u0301", 1}, {"\U0001f642", 2}, {"\xe9", 1}, {"\x1b", 1}}) {
        if (tui::width(text) != static_cast<std::size_t>(expected))
            return 1;
    }
    std::string_view rest = "\x1b[31m";
    if (tui::next_glyph(rest).text != "\ufffd" || rest != "[31m")
        return 1;
    std::cout << "text ok\n";
}
