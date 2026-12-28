#include "kernel/core/dispatch.hpp"

#include <stdint.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process.hpp"
#include "kernel/process/process_config.h"
#include "kernel/process/program.hpp"

extern "C" const Program kPrograms[];

namespace {
/** @brief The boot image is a terminated table of immutable named programs. */
Image find_image(const char* name) {
    for (const auto* program = kPrograms; program->name; ++program) {
        const char* left  = program->name;
        const char* right = name;
        while (*left != '\0' && *left == *right) {
            ++left;
            ++right;
        }
        if (*left == *right) {
            return program->image;
        }
    }
    return {};
}
}

void Kernel::system_call(Process& caller) {
    auto&               args      = caller.context.args;
    constexpr uintptr_t kExitMask = UINT8_MAX;
    caller.context.pc += rv64::kEcallBytes;
    switch (args.call) {
    case Call::kExit:
        Require((args.first & kExitMask) == 0, "worker failed");
        tasks_.finish(caller);
        return;
    case Call::kWrite:
        args.first = WriteConsole(caller.space, args.first, args.second);
        return;
    case Call::kGetPid:
        args.first = caller.pid;
        return;
    case Call::kYield:
        args.first   = 0;
        caller.state = State::kReady;
        return;
    case Call::kInvalid:
        break;
    }
    args.first = UINTPTR_MAX;
}

void Kernel::run_slice(Process& current) {
    while (current.state == State::kRunning) {
        const auto kTrap = RunUser(&current.context, current.space.satp());
        Require(kTrap.cause == rv64::kUserEcall, "unexpected user trap");
        system_call(current);
    }
}

void Kernel::run(const char* initial) {
    const auto kImage = find_image(initial);
    Require(tasks_.spawn(kImage, initial, "A") == process::kInitPid, "first worker");
    Require(tasks_.spawn(kImage, initial, "B") > process::kInitPid, "second worker");
    while (auto* current = tasks_.next()) {
        run_slice(*current);
    }
    for (const auto& slot : tasks_.entries()) {
        Require(slot.state == State::kFree, "unreaped process");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked frames");
    Print("all processes reaped, free pages: ");
    Decimal(Pages::self().available());
    Print("\n");
}
