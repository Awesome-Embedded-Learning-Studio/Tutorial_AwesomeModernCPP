/** @brief List the flat directory. */
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    return List() < 0 ? 1 : 0;
}
