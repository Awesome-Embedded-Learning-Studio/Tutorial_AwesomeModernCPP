#include <iostream>

#include "base/align.hpp"

int main() {
    struct Reading {
        const char* label;
        const char* value;
    };
    Reading rows[] = {{"SCK", "9.5"}, {"时钟", "19.5"}, {"备用", "100.0"}};
    for (const auto& row : rows) {
        std::cout << row.label << ' ' << row.value << " Hz\n";
    }
    std::cout << '\n';
    for (const auto& row : rows) {
        std::cout << tui::field(row.label, 8, false) << tui::field(row.value, 6, true) << " Hz\n";
    }
}
