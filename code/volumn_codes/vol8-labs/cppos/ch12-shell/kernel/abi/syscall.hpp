/** @brief System call numbers shared by the kernel and user programs. */
#pragma once

#include <stdint.h>

enum class Call : uintptr_t {
    kWrite   = 0,
    kExit    = 1,
    kGetPid  = 2,
    kYield   = 3,
    kSpawn   = 4,
    kWait    = 5,
    kPs      = 6,
    kMem     = 7,
    kList    = 8,
    kLoad    = 9,
    kSave    = 10,
    kRead    = 11,
    kInvalid = UINTPTR_MAX,
};
