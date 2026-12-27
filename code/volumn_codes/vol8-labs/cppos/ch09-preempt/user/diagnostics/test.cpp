/** @brief Check for the marker between the busy child's two messages on one CPU. */
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    const long kBusy = Spawn("busy");
    if (kBusy < 0) {
        Print("test: cannot start busy\n");
        return 1;
    }
    const long kMark       = Spawn("mark");
    const long kBusyStatus = Wait(kBusy);
    if (kMark < 0 || Wait(kMark) != 0 || kBusyStatus != 0) {
        Print("test: child failed\n");
        return 1;
    }
    Print("test: both children exited\n");
    return 0;
}
