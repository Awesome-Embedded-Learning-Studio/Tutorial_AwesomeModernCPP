/** @brief A yield suspends this instance until its own saved context is selected. */
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    const long kPid = GetPid();
    Print(args);
    Print(": running\n");
    if (kPid <= 0 || Yield() != 0 || GetPid() != kPid) {
        return 1;
    }
    Print(args);
    Print(": resumed\n");
    constexpr int kChildStatus = 37;
    return kChildStatus;
}
