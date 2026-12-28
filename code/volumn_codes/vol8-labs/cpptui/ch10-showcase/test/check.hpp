#pragma once

#include <cstdlib>
#include <iostream>
#include <source_location>
#include <string_view>

namespace cpptui::test {

/// Keep checks live in Release builds, with a location even when no debugger is attached.
inline void Check(bool passed, std::string_view message,
                  std::source_location where = std::source_location::current()) {
    if (!passed) {
        std::cerr << where.file_name() << ':' << where.line() << ": " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

}  // namespace cpptui::test
