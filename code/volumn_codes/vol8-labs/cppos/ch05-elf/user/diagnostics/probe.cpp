/** @brief Read the loaded data segment, its zero-filled tail and the initial stack. */
#include "user/runtime/runtime.hpp"

namespace {
// Volatile keeps both accesses visible in the optimized ELF image.
volatile int g_seed = 40;
volatile int g_result;
}

int Main(const char* args) {
    if (g_result != 0 || args[0] != '2' || args[1] != '\0') {
        return 1;
    }
    g_result = g_seed + (args[0] - '0');
    return g_result;
}
