/** @file runtime.cpp
 *  @brief User-side wrappers for system calls. */
#include "user/runtime/runtime.hpp"

#include <stddef.h>
#include <stdint.h>

#include <span>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/drivers/console_config.h"

long WriteAddress(uintptr_t address, size_t size) {
    return rv64::Invoke(Call::kWrite, address, size);
}

long Write(const char* data, size_t size) {
    return WriteAddress(reinterpret_cast<uintptr_t>(data), size);
}

long Read() {
    return rv64::Invoke(Call::kRead);
}

[[noreturn]] void Exit(int code) {
    for (;;) {
        rv64::Invoke(Call::kExit, code);
    }
}

long GetPid() {
    return rv64::Invoke(Call::kGetPid);
}

long Spawn(const char* name, const char* args) {
    return rv64::Invoke(Call::kSpawn, reinterpret_cast<uintptr_t>(name),
                        reinterpret_cast<uintptr_t>(args));
}

long Wait(long pid) {
    return rv64::Invoke(Call::kWait, pid);
}

long Ps() {
    return rv64::Invoke(Call::kPs);
}

long Mem() {
    return rv64::Invoke(Call::kMem);
}

long List() {
    return rv64::Invoke(Call::kList);
}

long LoadAddress(const char* name, uintptr_t address, size_t capacity) {
    return rv64::Invoke(Call::kLoad, reinterpret_cast<uintptr_t>(name), address, capacity);
}

long Load(const char* name, std::span<char> output) {
    return LoadAddress(name, reinterpret_cast<uintptr_t>(output.data()), output.size());
}

long Save(const char* name, const char* data, size_t size) {
    return rv64::Invoke(Call::kSave, reinterpret_cast<uintptr_t>(name),
                        reinterpret_cast<uintptr_t>(data), size);
}

long Yield() {
    return rv64::Invoke(Call::kYield);
}

void Print(const char* text) {
    while (*text != '\0') {
        size_t size = 0;
        while (size < console::kConsoleChunk && text[size] != '\0') {
            ++size;
        }
        const long kWritten = Write(text, size);
        if (kWritten <= 0) {
            return;
        }
        text += kWritten;
    }
}
