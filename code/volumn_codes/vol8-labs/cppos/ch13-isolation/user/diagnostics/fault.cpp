/** @brief Probe hardware permissions without dereferencing invalid C++ pointers. */
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/memory/page_config.h"
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    if (*args == 'k') {
        rv64::ProbeLoad(memory::kKernelText);
    } else if (*args == 't') {
        rv64::ProbeStore(memory::kImageBegin);
    } else {
        rv64::ProbeLoad(0);
    }
    Print("fault: unexpected access\n");
    return 1;
}
