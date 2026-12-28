/** @brief System call numbers shared by the kernel and user programs. */
#pragma once

#include <stdint.h>

enum class Call : uintptr_t {
    kReserved = 0,
    kExit     = 1,
    kInvalid  = UINTPTR_MAX,
};
