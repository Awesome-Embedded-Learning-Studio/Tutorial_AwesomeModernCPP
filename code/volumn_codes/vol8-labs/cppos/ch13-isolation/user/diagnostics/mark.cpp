/** @brief Make a second runnable process visible on the console. */
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Print("mark: running\n");
    return 0;
}
