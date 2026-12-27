/** @brief RV64 ABI boundaries. Only the assembly adapters name machine registers. */
#pragma once

#include <stdint.h>

#include "kernel/abi/syscall.hpp"

namespace rv64 {
inline constexpr uintptr_t kUserEcall  = 8;
inline constexpr uintptr_t kEcallBytes = 4;

enum class Service : uint8_t {
    kPutChar  = 1,
    kShutdown = 8,
};

extern "C" void WaitForInterrupt();

namespace detail {
extern "C" long EnvironmentCall(uintptr_t first, uintptr_t second, uintptr_t third,
                                uintptr_t number);
}

/** @brief User ecall returns the syscall result in a0. */
inline long Invoke(Call call, uintptr_t first = 0, uintptr_t second = 0, uintptr_t third = 0) {
    return detail::EnvironmentCall(first, second, third, static_cast<uintptr_t>(call));
}

/** @brief Legacy SBI services need only a0 as input. */
inline long Firmware(Service service, uintptr_t value = 0) {
    return detail::EnvironmentCall(value, 0, 0, static_cast<uintptr_t>(service));
}

}
