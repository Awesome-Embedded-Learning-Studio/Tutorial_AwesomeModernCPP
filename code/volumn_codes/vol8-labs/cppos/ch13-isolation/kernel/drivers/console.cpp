#include "kernel/drivers/console.hpp"

#include <stdint.h>

#include "kernel/device/rv64/cpu.hpp"

void Put(char byte) {
    rv64::Firmware(rv64::Service::kPutChar, static_cast<unsigned char>(byte));
}

void Print(const char* text) {
    while (*text != '\0') {
        Put(*text++);
    }
}

void Decimal(uint64_t number) {
    if (number >= 10) {
        Decimal(number / 10);
    }
    Put(static_cast<char>('0' + (number % 10)));
}

void Require(bool condition, const char* message) {
    if (!condition) {
        Print("panic: ");
        Print(message);
        Print("\n");
        Shutdown();
    }
}

void Shutdown() {
    rv64::Firmware(rv64::Service::kShutdown);
    for (;;) {
        rv64::WaitForInterrupt();
    }
}

long ReadConsole() {
    return rv64::Firmware(rv64::Service::kGetChar);
}
