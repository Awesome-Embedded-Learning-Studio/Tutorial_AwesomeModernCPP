#include <iostream>

#include "base/status.hpp"
#include "base/text.hpp"

int main() {
    std::cout << status(3, 4) << '\n';
    for (std::string_view s : {"e\u0301", "\u00e9", "\U0001f642", "A中B"}) {
        std::cout << s << " bytes=" << s.size() << " columns=" << tui::width(s) << '\n';
    }
}
