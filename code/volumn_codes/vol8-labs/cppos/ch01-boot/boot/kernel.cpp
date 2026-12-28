#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    Shutdown();
}
