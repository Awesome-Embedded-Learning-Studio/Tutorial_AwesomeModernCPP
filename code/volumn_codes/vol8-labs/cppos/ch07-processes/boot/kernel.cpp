/** @brief Enter the kernel after the stack and BSS are ready. */
#include "kernel/core/dispatch.hpp"
#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Kernel{}.run("worker");
    Shutdown();
}
