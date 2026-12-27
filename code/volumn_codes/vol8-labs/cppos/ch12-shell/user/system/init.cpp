/** @brief Reap the shell and replace it after abnormal termination. */
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    for (;;) {
        const long kPid = Spawn("shell");
        if (kPid < 0) {
            Print("init: cannot start shell\n");
            return 1;
        }
        const long kStatus = Wait(kPid);
        if (kStatus <= 0) {
            return kStatus < 0 ? 1 : 0;
        }
        Print("init: restarting shell\n");
    }
}
