/** @brief Wait for a live child, then collect a child that has already exited. */
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    constexpr long kChildStatus = 37;
    const long     kChild       = Spawn("worker", "child");
    if (kChild < 0 || Wait(kChild) != kChildStatus || Wait(kChild) != -1) {
        return 1;
    }
    Print("wait: status 37\n");
    const long kHello = Spawn("hello");
    if (kHello < 0 || Yield() != 0 || Wait(kHello) != 0 || Wait(kHello) != -1) {
        return 1;
    }
    Print("wait: reaped once\n");
    return 0;
}
