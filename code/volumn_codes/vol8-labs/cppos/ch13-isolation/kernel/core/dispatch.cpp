#include "kernel/core/dispatch.hpp"

#include <stdint.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
#include "kernel/drivers/timer.hpp"
#include "kernel/fs/files.hpp"
#include "kernel/fs/fs_config.h"
#include "kernel/fs/ramfs.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/process/process.hpp"
#include "kernel/process/process_config.h"
#include "kernel/process/program.hpp"

extern "C" const Program kPrograms[];

void Kernel::mount_programs() {
    for (const auto* program = kPrograms; program->name; ++program) {
        Require(files_.mount(program->name, program->image), "image directory");
    }
    static constexpr unsigned char kSample[] = {'a', 'b'};
    Require(files_.mount("sample", {.data = kSample, .size = sizeof(kSample)}), "sample");
}

long Kernel::spawn(const Process& caller) {
    char        name[fs::kNameSize];
    char        arguments[process::kArgumentSize];
    const auto& args = caller.context.args;
    if (!caller.space.string(name, args.first, sizeof(name)) ||
        !caller.space.string(arguments, args.second, sizeof(arguments))) {
        return -1;
    }
    return tasks_.spawn(caller.pid, files_.find(name), name, arguments);
}

void Kernel::system_call(Process& caller) {
    auto&               args      = caller.context.args;
    constexpr uintptr_t kExitMask = UINT8_MAX;
    caller.context.pc += rv64::kEcallBytes;
    switch (args.call) {
    case Call::kExit:
        Require(caller.pid != process::kInitPid || (args.first & kExitMask) == 0,
                "initial process failed");
        tasks_.finish(caller, static_cast<long>(args.first & kExitMask));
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
    case Call::kSpawn:
        args.first = spawn(caller);
        return;
    case Call::kWait:
        tasks_.wait(caller, static_cast<long>(args.first));
        return;
    case Call::kPs:
        ShowTasks(tasks_);
        args.first = 0;
        return;
    case Call::kMem:
        Print("free pages: ");
        Decimal(Pages::self().available());
        Print("\n");
        args.first = 0;
        return;
    case Call::kList:
        args.first = ListFiles(files_);
        return;
    case Call::kLoad:
    case Call::kSave:
        args.first = TransferFile(files_, caller);
        return;
    case Call::kRead:
        caller.state = State::kReading;
        return;
    case Call::kInvalid:
        break;
    }
    args.first = UINTPTR_MAX;
}

void Kernel::run_slice(Process& current) {
    StartSlice();
    while (current.state == State::kRunning) {
        const auto kTrap = RunUser(&current.context, current.space.satp());
        if (kTrap.cause == rv64::kTimerInterrupt) {
            current.state = State::kReady;
            return;
        }
        if (kTrap.cause == rv64::kUserEcall) {
            system_call(current);
        } else {
            Print("fault: pid ");
            Decimal(current.pid);
            Print(" cause ");
            Decimal(kTrap.cause);
            Print(" address ");
            Decimal(kTrap.value);
            Print("\n");
            constexpr uintptr_t kFaultFlag = 1U << 7U;
            Require(current.pid != process::kInitPid, "initial process fault");
            tasks_.finish(current,
                          static_cast<long>(kFaultFlag | (kTrap.cause & (kFaultFlag - 1U))));
            return;
        }
    }
}

void Kernel::poll_console() {
    if (auto* reader = tasks_.reader()) {
        const long kByte = ReadConsole();
        if (kByte >= 0) {
            reader->context.args.first = kByte;
            reader->state              = State::kReady;
        }
    }
}

void Kernel::run(const char* initial) {
    mount_programs();
    Require(
        tasks_.spawn(process::kNoParent, files_.find(initial), initial, "") == process::kInitPid,
        "initial process");
    for (;;) {
        poll_console();
        if (auto* current = tasks_.next()) {
            run_slice(*current);
        } else if (tasks_.reader()) {
            StartSlice();
            rv64::WaitForInterrupt();
        } else {
            break;
        }
    }
    for (const auto& slot : tasks_.entries()) {
        Require(slot.state == State::kFree, "unreaped process");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked frames");
    Print("all processes reaped, free pages: ");
    Decimal(Pages::self().available());
    Print("\n");
}
