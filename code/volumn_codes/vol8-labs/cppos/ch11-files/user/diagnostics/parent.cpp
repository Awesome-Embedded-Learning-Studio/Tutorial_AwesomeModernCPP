/** @brief Wait for a live child, then collect a child that has already exited. */
#include "user/runtime/runtime.hpp"

namespace {
bool run_child(const char* name, const char* args = "", long expected = 0) {
    const long kPid = Spawn(name, args);
    return kPid > 0 && Wait(kPid) == expected;
}
}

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
    if (!run_child("test")) {
        return 1;
    }
    if (!run_child("ls") || !run_child("ps") || !run_child("mem") || Spawn("missing") != -1) {
        return 1;
    }
    Print("directory ok\n");
    if (!run_child("write", "note hello from RAM") || !run_child("cat", "note") ||
        !run_child("write", "hello denied", 1) || !run_child("cat", "note")) {
        return 1;
    }
    Print("file round-trip ok\n");
    return 0;
}
