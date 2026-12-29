#include <iostream>
#include <string>

#include "base/width.hpp"

int main() {
    for (std::string_view s : {"A中B", "SCK", "时钟", "e\u0301"}) {
        auto w = tui::simple_width(s);
        std::cout << s << std::string(w < 8 ? 8 - w : 0, ' ') << "| bytes=" << s.size()
                  << " columns=" << w << '\n';
    }
}
