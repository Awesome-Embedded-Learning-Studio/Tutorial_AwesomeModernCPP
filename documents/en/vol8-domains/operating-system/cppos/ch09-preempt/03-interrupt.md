---
title: "When Time Runs Out During a Kernel Serial Write"
description: "We hook the timer up to run_slice, deliberately spend an extra twenty milliseconds in a system call, and use the user-mode resume address to see when a Supervisor interrupt is delivered."
chapter: 9
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch09-preempt/03-interrupt.md
  source_hash: a80e520ba60ade3fd317e360121e15ffb629a873b718a7303d4ce2445cae979a
  translated_at: '2026-12-29T06:13:59+00:00'
  engine: anthropic
  token_count: 3354
---

# When Time Runs Out During a Kernel Serial Write

[Last time we calculated the timer reading ten milliseconds from now](./02-deadline.md), but we haven't handed it to the firmware yet. Think about this for a moment. Suppose we've given `busy` ten milliseconds, and a little over nine milliseconds go by before it calls `Write` to ask the kernel to print `busy: begin`. If the ten milliseconds are up just as we've written the `b`, who finishes writing the rest?

You might be thinking that we've spent several stations saving registers, so why not save how many characters we've written too? Couldn't we just restore everything and carry on writing the next time it's our turn? Open `kernel/device/rv64/trap.hpp` and look for the stack pointers in `Context`. Can you find `kernel_sp` and `sp`? I'd like you to see where we save each one.

## Are two stack pointers enough to pause the kernel halfway through

We'll keep working on Linux with the C++23 project from the last article. There's no need to change the assembly yet. Pull up `RunUser` and `from_user` together in the terminal.

```bash
cd ~/cppos-lab/mine
sed -n '/^RunUser:/,/^supervisor_fault:/p' kernel/device/rv64/trap.S
```

We're still on the kernel stack as we enter `RunUser`. Look at these first few lines. `a0` points to the current process's `Context`, so `0(a0)` is exactly the space we reserved right at the front for `kernel_sp`.

```asm
    addi sp, sp, -KERNEL_FRAME
    kernel_registers sd
    sd sp, 0(a0)
    la t0, from_user
    csrw stvec, t0
    csrw sscratch, a0
```

We make room for the registers the kernel needs to keep, then record the current `sp` only once we've saved them all. When the user program traps into the kernel, we can use this number to find that area again, restore the registers, and return from `RunUser`. Notice when we save `sp`. The kernel doesn't even know how many bytes the user wants to write yet, let alone which iteration of `WriteConsole` it's on.

Look a little further down. We leave the pointer from `a0` in `sscratch`. When we reach `from_user`, the very first instruction swaps it with the user's `t6`. Now we have the address where we can save the registers, and we haven't lost what was in `t6` either.

```asm
    csrrw t6, sscratch, t6
    beqz t6, supervisor_fault
    user_registers sd
    csrr t0, sstatus
    andi t0, t0, SSTATUS_SPP
    bnez t0, supervisor_fault
    csrrw t0, sscratch, zero
    sd t0, CTX_T6(t6)
    csrr t0, sepc
    sd t0, CTX_PC(t6)
```

Expand `user_registers sd` and you'll see us save `x1` through `x30` one by one. Among them, `x2` is the user's own `sp`. When we use `csrrw` again to retrieve the user's `t6`, we also write zero to `sscratch`. Think about what would happen if we'd already returned to the kernel and the CPU entered through that same `from_user` while we were writing to the serial port in `WriteConsole`. What would the first instruction swap out?

This time the pointer we get back is zero, and the second instruction sends us straight to `supervisor_fault`. Even if the pointer happened to be nonzero, we still read `SPP` in `sstatus` below to see whether we were running in Supervisor mode before the trap. Look at the end of the file. At `supervisor_fault` we just write an exclamation mark to the serial console and ask the firmware to shut down. We never gave the scheduler a saved kernel context for a call partway through execution in the first place.

So I'll take a simpler approach this time. While the kernel itself is running, we won't let a Supervisor timer interrupt come in and switch processes. Even if the deadline has arrived, the interrupt has to wait for the kernel to finish the call at hand. How much longer will `mark` have to wait that way? We'll deliberately slow the kernel down in a moment and see.

## Why an enabled interrupt can still have to wait

Turn to the `EnableInterrupt` we wrote last time and see which register we changed to enable timer interrupts:

```asm
    csrs sie, a0
```

Now go back to `RunUser` and look at what it writes before returning to user mode. Don't mistake `sie` and `sstatus.SIE` for the same thing.

```asm
    li t0, SSTATUS_SPIE
    csrw sstatus, t0
```

Last time we changed the register called `sie`. Its bit 5, `STIE`, controls Supervisor timer interrupts specifically. The two lines above change a different register, `sstatus`. When we're running in Supervisor mode, whether we can take a Supervisor interrupt also depends on its `SIE` bit. Even with `STIE` enabled in `sie`, `sstatus.SIE` can still be zero while the kernel runs. <RefLink :id="1" preview="The meanings of sstatus.SIE, SPIE, and SPP, and the interrupt conditions involving sip and sie." />

As it happens, we used `1 << 5` in both places. Look back at the start of `trap.S`. Bit 5 in `sstatus` is called `SPIE`, and it holds the previous interrupt-enable state. The value we write here sets only `SPIE` to one, leaving both `SIE` and `SPP` zero. When `sret` executes, the CPU returns to user mode as directed by `SPP` and at the same time copies `SPIE` back into `SIE`.

Don't take this to mean that a Supervisor interrupt can interrupt a user program only because that line restored `SIE` to one. We're now running in the less privileged user mode, and the CPU doesn't look at `sstatus.SIE` when deciding whether to take a Supervisor interrupt there. As long as the interrupt has been delegated to Supervisor mode, the corresponding enable bit is set, and a request is pending, we can trap from user mode.

To check whether this interrupt was delegated to Supervisor mode at boot, look it up in the boot log we saved last time:

```bash
grep -a MIDELEG build-09/coop.log
```

I got `0x0000000000001666`. Take just the low two hex digits, `66`, and do a bitwise AND with our `0x20`. We get `0x20` back, so bit 5 is indeed set. The more privileged Machine mode manages `mideleg`. We don't need to write it ourselves in our Supervisor-mode kernel. <RefLink :id="2" preview="Interrupt delegation in Machine mode and changes to interrupt-enable bits on trap entry and return." />

When the CPU actually enters Supervisor mode from user mode, the hardware saves the old `SIE` in `SPIE` and clears `SIE` to zero. We don't turn it back on when we call `WriteConsole` in C++ afterwards. So even if the timer expires in there, the interrupt request has to wait for us to finish the serial write. The `sip.STIP` you'll see in the manual indicates that a Supervisor timer interrupt is pending.

::: warning
Don't turn on `sstatus.SIE` in `StartSlice` while you're at it. We've only set up an entry path for traps from user mode, and we don't keep a separate set of state for an unfinished kernel call for each process. When I say the kernel isn't preemptible, I mean that we don't use this kind of interrupt to switch processes partway through Supervisor-mode execution. Don't infer that Machine mode can't intervene, or that a fault in the kernel won't raise an exception.
:::

## A return from RunUser needn't mean a system call

Open `kernel/core/dispatch.cpp` and add one line below the one that includes `output.hpp`. We also need to replace `Kernel::run_slice` with the version below. Make both changes before you run it.

```cpp
#include "kernel/drivers/timer.hpp"
```

```cpp
void Kernel::run_slice(Process& current) {
    StartSlice();
    while (current.state == State::kRunning) {
        const auto kTrap = RunUser(&current.context, current.space.satp());
        if (kTrap.cause == rv64::kTimerInterrupt) {
            current.state = State::kReady;
            return;
        }
        Require(kTrap.cause == rv64::kUserEcall, "unexpected user trap");
        system_call(current);
    }
}
```

Look at the return value of `RunUser`. The end of the assembly reads `scause` and `stval`, which we receive as `cause` and `value` in `Trap`, respectively. On RV64, a one in the top bit of `scause` tells us we've got an interrupt. The remaining bits tell us which kind. The Supervisor timer interrupt is number 5, so we're looking for `0x8000000000000005`. That's the `kInterruptBit | kTimerCause` from the last article.

If we only checked for a 5 in the low bits, we'd be in trouble. Look at the `scause` table and you'll find a 5 in the column for a zero top bit too. It means a load access fault. If we mistook a load fault for time running out, the next time the scheduler picked that program it might well fault again in the same place. I'd rather have the `Require` below report the error on the spot than have this program come back and fault round after round.

Now look at the start of `system_call`. Remember why we change the return address for the user program?

```cpp
caller.context.pc += rv64::kEcallBytes;
```

When the user executes `ecall` to enter the kernel, `sepc` points at `ecall` itself. If we returned as is, the user program would make the same request all over again. So we add the four bytes occupied by `ecall`, and when we go back we can continue with the instruction that follows. <RefLink :id="2" preview="When ECALL raises an exception, the address saved is that of ECALL itself." />

But when the timer interrupts the loop, the address we have is exactly where we need to resume. Look at [the loop we disassembled last time](./01-busy.md). Suppose the saved address is `0x1009e`, where `sw` is about to write a number to the stack. Adding four gives `0x100a2`. We've even skipped the increment at `0x100a0` in between! That's why we leave `pc` untouched in the timer branch and don't put a zero for “call succeeded” in the user's `a0` either. The user program hasn't asked us to do anything this time. `a0` may still hold a number the loop is about to use.

Why didn't I put `StartSlice()` inside the `while`? Think about what would happen. When `Write` returns normally, `current` is still running, and the next trip around the `while` would schedule another ten milliseconds. If a program asked for its own process ID every few milliseconds, wouldn't it get another ten milliseconds every time it asked? With this line outside the loop, consecutive system calls in the same turn share the original deadline.

```bash
cd ~/cppos-lab/mine
cmake --build build-09 --target kernel
llvm-nm -nC build-09/kernel.elf | grep -E 'ReadTime|EnableInterrupt|StartSlice'
```

This time I finally found these functions in the linked kernel. Even if your addresses differ, as long as you can find the following function names, you're ready for the experiment.

```text
0000000080201850 T ReadTime
0000000080201856 T EnableInterrupt
0000000080201dac T StartSlice()
```

## Deliberately spend two time slices in the kernel

I'd like you to see how far the user program has got by the time we can handle an interrupt that we couldn't handle immediately when time was up. Make a separate directory in `lab`. Both the original project and the copy still use ten-millisecond time slices. We'll change just one place in the copy to slow `busy` down, making the kernel spend an extra twenty milliseconds every time it writes to the serial console.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/late-timer && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/late-timer/
cd ~/cppos-lab/lab/late-timer
pwd
```

Check that the directory ends in `lab/late-timer`. If `mkdir` told you that directory already existed, choose a new name for the copy before you start. Add the configuration header at the top of `dispatch.cpp` in the copy:

```cpp
#include "kernel/drivers/timer_config.h"
```

Now find the serial write case in `system_call`. Replace everything from the `case` on the first line below through the `return` of that branch.

```cpp
    case Call::kWrite:
        args.first = WriteConsole(caller.space, args.first, args.second);
        if (caller.name[0] == 'b') {
            const auto kStart = rv64::ReadTime();
            Print("inside write\n");
            while (rv64::ReadTime() - kStart < 2 * timer::kSliceTicks) {
            }
            Print("leaving write, pc=");
            Decimal(caller.context.pc);
            Print("\n");
        }
        return;
```

As it happens, only `busy` starts with `b` here, so we can pick it out by the first letter. The `Print` we call is the kernel's own print function. It won't go back around through the user's `Write` again. The loop body may be empty, but we have to read the timer every time we check the condition. We wait for the length of two time slices before leaving, and on the way out we print the user address where we plan to resume execution.

Next, find `run_slice` in the same file. We want the user address at the instant the timer interrupt arrives, so find this line in the timer branch that changes the process state:

```cpp
current.state = State::kReady;
```

Insert the following lines just before it. We'll look only at the first interrupt, or the serial output will fill the screen before our hundred million iterations are up.

```cpp
            static unsigned samples = 0;
            if (samples < 1) {
                ++samples;
                Print("timer, pc=");
                Decimal(current.context.pc);
                Print("\n");
            }
```

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 10
```

```text
busy: begin
inside write
leaving write, pc=65660
timer, pc=65660
mark: running
busy: end
inside write
leaving write, pc=65660
test: both children exited
all processes reaped, free pages: 256
```

Look at that. The address we printed on the way out is identical to the address saved on interrupt. Convert it to hexadecimal with `printf '0x%x\n' 65660` and we get `0x1007c`. Type the following command in the copy and compare it with the address you printed. The instruction I found was the `ret` in the user program.

```bash
llvm-objdump -d --no-show-raw-insn build-09/kernel-programs/busy.elf | grep -A 1 ecall
```

```text
10078:       ecall
1007c:       ret
```

The first `65660` is the address we'd already added four to when handling `Write`. By the time the kernel was finally ready to return to user mode, the timer request had been waiting for quite a while. This time `busy` didn't even get to execute the `ret` after `ecall` before the CPU entered Supervisor mode again, so the second `65660` still points to `ret`. With a different emulator or firmware, the first interrupt may not fall here. Check against your own disassembly for this run. There's something else rather interesting in this log: `mark` has finished printing, and `busy` may not even have reached the start of its loop yet!

Look at the second `inside write`. You might ask why there's no `timer, pc=` after `busy: end` when we made that write wait an extra twenty milliseconds too. I limited the number of prints in the code! We can't infer from the absence of a print that the timer never fired again. Even if you change `samples < 1` to `samples < 2`, the second address you see may not be the one we return to after writing `end`. We've got a hundred million iterations in between, plenty of time to take lots of interrupts.

## Set a deadline in firmware but leave STIE off

We've spent a while looking at the switch in `sstatus`. I'd like to try the reverse now. Suppose we leave `sret` and all the assembly that enters user mode alone, tell the firmware the deadline as usual, and remove just the line that enables `sie.STIE`. Do you think `Require` will report an error?

You might want to change `kTimerInterrupt` directly to see whether we still get into the `if` we just wrote. That would make the condition false, all right, but the interrupt we enabled would still send the CPU to `from_user`. Once we'd saved the registers and returned to C++ to find that the cause didn't match, the `Require` below would report an error. What I want to try is letting `busy` compute all the way to the end without entering `from_user` even once because of a timer request. So we'll change just the enable bit and leave the code that recognizes the interrupt cause alone. If a timer interrupt does still get through, we'll still have a chance to see `mark` print early.

Make another copy from the original project this time. The delay we added last time would affect our observations of the loop in `busy`, so I'll leave it in `late-timer`. If you've used `timer-mask` before, remember to pick a different name for the copy below.

```bash
cd ~/cppos-lab
mkdir lab/timer-mask && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/timer-mask/
cd ~/cppos-lab/lab/timer-mask
pwd
```

Open `kernel/drivers/timer.cpp` in the copy, find the last call in `StartSlice`, and just comment it out. Put `//` before `rv64::EnableTimer();`. Keep both the timer read above and the line that checks the return value of `Firmware`. We'll restart QEMU to make sure the kernel hasn't executed the line we just commented out in any scheduling decision before `busy` runs.

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 5
```

```text
busy: begin
busy: end
mark: running
test: both children exited
all processes reaped, free pages: 256
```

I didn't see `panic: SBI TIME`, and the user programs did finish. Look back at what `Require` checks. The firmware can return success as soon as it sets the next deadline. As for whether Supervisor mode will accept the timer interrupt request, we haven't turned that switch on yet. Even if `busy` has been running in user mode for a long time, writing a deadline doesn't make the CPU bypass `sie.STIE` to deliver the interrupt to us.

Did you notice I made a point of restarting the entire system? Suppose we checked `current.name` every time and skipped `EnableTimer` whenever it was the turn of `busy`. Think back. Wouldn't the very first program, `parent`, already have had the kernel set bit 5? By the time `busy` gets a turn, the CPU is still using the same `sie`, and we haven't cleared the bit anywhere. Skipping a single set operation and actively clearing an existing one bit have very different effects.

If we turned it on the first time, why keep calling it? Look at how `csrs` works. Set a bit that's already one and it's still one. We put all the conditions needed at the start of a scheduling turn in `StartSlice`. That way you can tell where the switch is just by reading this function, without having to look up the boot code separately. The deadline we give the firmware, though, is a different number every time. Don't drop the `Firmware` call above just because the enable bit hasn't changed.

Stay in the `timer-mask` copy and remove the `//` we just added before `EnableTimer`. Repeat the build and run commands above and see whether `mark` prints before `end` again. Then type `cd ~/cppos-lab/mine` to go back to the original project. In the next article we'll [try the original hundred-million-iteration loop again](./04-round-robin.md) and find the instruction the timer interrupted.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: sstatus, sip, sie, sepc and scause" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: trap delegation, ECALL and trap return" url="https://docs.riscv.org/reference/isa/v20240411/priv/machine.html" />
</ReferenceCard>
