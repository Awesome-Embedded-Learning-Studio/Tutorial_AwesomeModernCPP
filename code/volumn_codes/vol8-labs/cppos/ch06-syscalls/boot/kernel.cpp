/** @brief One ELF image, one private address space, one saved context. */
#include <stdint.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"
#include "kernel/process/load.hpp"
#include "kernel/process/program.hpp"

extern "C" const Program kPrograms[];

namespace {
void run_image() {
    Space   space;
    Context context{};
    Require(LoadUser(space, context, kPrograms[0].image, ""), "ELF load");
    for (;;) {
        const auto kTrap = RunUser(&context, space.satp());
        Require(kTrap.cause == rv64::kUserEcall, "unexpected trap");
        auto& args = context.args;
        if (args.call == Call::kExit) {
            Require(args.first == 0, "user exit");
            return;
        }
        context.pc += rv64::kEcallBytes;
        args.first = args.call == Call::kWrite ? WriteConsole(space, args.first, args.second) : -1;
    }
}
}

extern "C" void KernelMain() {
    run_image();
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Print("user image released\n");
    Shutdown();
}
