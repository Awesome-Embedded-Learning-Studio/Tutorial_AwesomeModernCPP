/** @brief Ask the kernel to list processes. */
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    return Ps() < 0 ? 1 : 0;
}
