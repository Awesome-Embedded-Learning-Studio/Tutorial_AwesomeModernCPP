/** @brief A new user process starts here with its argument string in a0. */
#include "user/runtime/runtime.hpp"

extern "C" [[noreturn]] void UserStart(const char* args) {
    Exit(Main(args));
}
