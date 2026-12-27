/** @file runtime.cpp
 *  @brief User-side wrappers for system calls. */
#include "user/runtime/runtime.hpp"

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"

[[noreturn]] void Exit(int code) {
    for (;;) {
        rv64::Invoke(Call::kExit, code);
    }
}
