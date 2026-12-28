#pragma once

#include <cstdlib>
#include <iostream>
#include <source_location>

inline void Check(bool passed, std::source_location location = std::source_location::current()) {
    if (!passed) {
        std::cerr << location.file_name() << ':' << location.line() << ": check failed in "
                  << location.function_name() << '\n';
        std::abort();
    }
}
