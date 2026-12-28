/** @brief No ELF loader yet. Map a tiny position-independent program directly. */
#include <stddef.h>
#include <stdint.h>

#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"

extern "C" const unsigned char kProbe[];
extern "C" const size_t        kProbeSize;

extern "C" void KernelMain() {
    {
        constexpr uintptr_t kExpected = 42;
        Context             context{};
        context.pc = memory::kImageBegin;
        context.sp = memory::kUserTop;
        Space space;
        Require(space.create() && space.map(context.pc, Access::kExecute, kProbe, kProbeSize),
                "code");
        Require(space.map(context.sp - memory::kPageSize, Access::kWrite), "stack");
        const auto kTrap = RunUser(&context, space.satp());
        Require(kTrap.cause == rv64::kUserEcall && context.args.first == kExpected, "user ecall");
        Print("U-mode ecall: ");
        Decimal(context.args.first);
        Print("\n");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Print("back in supervisor mode\n");
    Shutdown();
}
