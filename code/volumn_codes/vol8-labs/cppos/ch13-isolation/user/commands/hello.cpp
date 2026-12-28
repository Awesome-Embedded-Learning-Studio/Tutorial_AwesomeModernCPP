/** @brief Confirm that user code can write to the console. */
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Print("hello from user\n");
    return 0;
}
