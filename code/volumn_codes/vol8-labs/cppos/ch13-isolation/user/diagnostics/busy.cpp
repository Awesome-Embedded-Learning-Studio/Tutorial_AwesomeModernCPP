/** @brief Use CPU time without making any system call between the two messages. */
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    constexpr unsigned kIterations = 100'000'000;
    volatile unsigned  progress    = 0;
    Print("busy: begin\n");
    for (unsigned i = 0; i < kIterations; ++i) {
        progress = i + 1;
    }
    Print("busy: end\n");
    return progress == kIterations ? 0 : 1;
}
