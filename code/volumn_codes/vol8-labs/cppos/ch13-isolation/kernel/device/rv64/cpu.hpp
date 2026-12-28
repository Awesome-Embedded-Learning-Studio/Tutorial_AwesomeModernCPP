/** @brief RV64 ABI boundaries. Only the assembly adapters name machine registers. */
#pragma once

#include <stdint.h>

#include "kernel/abi/syscall.hpp"

namespace rv64 {
inline constexpr uintptr_t kUserEcall      = 8;
inline constexpr uintptr_t kEcallBytes     = 4;
inline constexpr uintptr_t kTimerCause     = 5;
inline constexpr uintptr_t kInterruptBit   = 1ULL << 63U;
inline constexpr uintptr_t kTimerInterrupt = kInterruptBit | kTimerCause;

enum class Service : uint32_t {
    kPutChar  = 1,
    kGetChar  = 2,
    kShutdown = 8,
    kTime     = 0x54494d45,
};

extern "C" uint64_t ReadTime();
extern "C" void     WaitForInterrupt();
extern "C" void     EnableInterrupt(uintptr_t mask);
extern "C" void     ProbeLoad(uintptr_t address);
extern "C" void     ProbeStore(uintptr_t address);

namespace detail {
extern "C" long EnvironmentCall(uintptr_t first, uintptr_t second, uintptr_t third,
                                uintptr_t number);
}

/** @brief User ecall returns the syscall result in a0. */
inline long Invoke(Call call, uintptr_t first = 0, uintptr_t second = 0, uintptr_t third = 0) {
    return detail::EnvironmentCall(first, second, third, static_cast<uintptr_t>(call));
}

/** @brief Legacy SBI console services and TIME function zero need only a0 as input. */
inline long Firmware(Service service, uintptr_t value = 0) {
    return detail::EnvironmentCall(value, 0, 0, static_cast<uintptr_t>(service));
}

inline void EnableTimer() {
    EnableInterrupt(1ULL << kTimerCause);
}
}
