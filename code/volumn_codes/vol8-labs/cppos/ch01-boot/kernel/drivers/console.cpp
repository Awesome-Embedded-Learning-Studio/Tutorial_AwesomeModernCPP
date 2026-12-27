#include "kernel/drivers/console.hpp"

#include "kernel/device/rv64/cpu.hpp"

void Put(char byte) {
    rv64::Firmware(rv64::Service::kPutChar, static_cast<unsigned char>(byte));
}

void Print(const char* text) {
    while (*text != '\0') {
        Put(*text++);
    }
}

void Shutdown() {
    rv64::Firmware(rv64::Service::kShutdown);
    for (;;) {
        rv64::WaitForInterrupt();
    }
}
