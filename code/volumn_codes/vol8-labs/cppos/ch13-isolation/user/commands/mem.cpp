/** @brief Show the kernel's memory counters. */
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    return Mem() < 0 ? 1 : 0;
}
