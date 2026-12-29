---
title: "Who Accessed Which Address? Getting the Kernel to Report the Cause"
description: "We trace scause, stval, and sepc through the RV64 exception entry point, run fault three times, and check cause codes 13 and 15 against the faulting addresses."
chapter: 13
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
  source: documents/vol8-domains/operating-system/cppos/ch13-isolation/03-report.md
  source_hash: 829b58b8f9340eaed4e6f2e35419c3beb955dc35ed10eb1b99593d14889ff124
  translated_at: '2026-12-29T06:25:42+00:00'
  engine: anthropic
  token_count: 2028
---

# Who Accessed Which Address? Getting the Kernel to Report the Cause

Last time we typed `fault`, the kernel gave us a curt `panic: unexpected user trap` and shut down. I know I meant for that program to read address zero, but where in that message does it say that's what it actually tried to read? What if we got the user program's entry point wrong and the processor never even fetched the first instruction of `Main`? Would the kernel have printed exactly the same thing?

Let's see what the processor recorded. If you remember the assembly we wrote at Station 4, you may already have spotted the two numbers I made a point of bringing back in the structure `RunUser` returns. We've been retrieving both of them all along, only to compare one against a handful of constants and throw everything else away.

## Where the Processor Returns to Our C++ Code

Open `kernel/device/rv64/trap.S` in your Linux terminal. We won't change the assembly this time, but let's get a few instructions straight so we don't mistake the address of the faulting instruction for the address it tried to read.

```bash
cd ~/cppos-lab/mine
grep -nE 'stvec|from_user|supervisor_fault|sepc|scause|stval|satp' kernel/device/rv64/trap.S
less kernel/device/rv64/trap.S
```

Look at `la t0, from_user` and `csrw stvec, t0` under `RunUser:`. Before we even enter the user program, we tell the processor where to go to handle the next trap. A trap here means the processor transfers control from the current program to the code that handles an exception or interrupt. Last time, when `fault` couldn't read the data, the processor jumped to `from_user`. We didn't put an extra “if the read fails, call the kernel” in `ProbeLoad`.

Follow the code down from `from_user:`. The address of the `Context` we passed to `RunUser` is in `sscratch`. Once `csrrw` swaps it into `t6`, `user_registers sd` has somewhere to save the user's registers. Now find `andi t0, t0, SSTATUS_SPP`. This checks the processor's privilege level just before the trap. If the `Context` address we retrieved is zero, or if `SPP` tells us we were already in supervisor mode, we branch to `supervisor_fault` at the end of the file. All that code does is print a `!` and ask the firmware to shut down.

Walk through it with the `fault` that just failed in user mode. The `Context` address we passed in was nonzero and `SPP` was zero, so neither check sent us to `supervisor_fault`. Follow `from_user` to the `ret` at the end and we're back in `Kernel::run_slice`, the function that called `RunUser`. Only now does the C++ code we're about to add get a chance to handle the exception. If something goes wrong inside the kernel, we can't even count on our own saved state being intact. We can't just pick a user process at random, terminate it, and carry on as if nothing happened.

Now look at the last few instructions of `from_user`. I've copied the section starting where we read `sepc`. Let's see where each piece of information the processor left us ends up.

```asm
    csrr t0, sepc
    sd t0, CTX_PC(t6)
    csrw satp, zero
    sfence.vma
    ld sp, 0(t6)
    kernel_registers ld
    addi sp, sp, KERNEL_FRAME
    csrr a0, scause
    csrr a1, stval
    ret
```

Take the `sb` from last time's `fault text`, for example. To record which instruction went wrong, the processor puts the address of `sb` in `sepc`. We save it in the `pc` field of `Context`. Whether we ever execute that `sb` again is up to the kernel. Read a little farther down. We switch back to running without address translation, restore the kernel stack and registers, and only just before `ret` do we read `scause` and `stval` into `a0` and `a1`, respectively.

Press `q` to get back to the terminal, then compare that code with the declaration in `kernel/device/rv64/trap.hpp`:

```cpp
struct Trap {
    uintptr_t cause;
    uintptr_t value;
};

extern "C" Trap RunUser(Context* context, uintptr_t satp);
```

Look at `Trap`. It contains two integers, each big enough to hold an address. Under the RV64 calling convention we're using, a structure like that can be returned in two integer registers. So the `scause` we put in `a0` becomes `cause`, and the `stval` we put in `a1` becomes `value`. For `sepc`, though, we have to look elsewhere, in `current.context.pc`. <RefLink :id="1" preview="The RISC-V integer calling convention and the registers used for return values." />

## Which Cases the Kernel Already Recognizes

Now turn to `kernel/device/rv64/cpu.hpp`. Just above the two function declarations we added for user programs last time, there's a group of constants we left there at Station 9:

```cpp
inline constexpr uintptr_t kUserEcall      = 8;
inline constexpr uintptr_t kEcallBytes     = 4;
inline constexpr uintptr_t kTimerCause     = 5;
inline constexpr uintptr_t kInterruptBit   = 1ULL << 63U;
inline constexpr uintptr_t kTimerInterrupt = kInterruptBit | kTimerCause;
```

Why did we insist on including the top bit back then? Couldn't we just compare against 5? On RV64, `scause` uses its top bit to distinguish interrupts from synchronous exceptions. When the timer expires, it can interrupt the current program. What we see is a supervisor timer interrupt with the top bit set to 1 and a 5 in the remaining bits. Change the top bit to zero and look it up again. The number below it is still 5, but now the entry says load access fault. There's no telling those two causes apart from the low bits alone. <RefLink :id="2" preview="The interrupt bit in scause, exception codes, and the conditions that determine the value of stval." />

We actually see cases with the top bit clear all the time. When `hello` wants to print the line we wrote, for instance, or the shell wants to wait for its child, both use system calls. The user program executes `ecall` and the processor reports synchronous exception number 8. So don't take a zero in the top bit as a sure sign that somebody wrote a buggy user program.

I'm going to leave the timer and system call handling in `Kernel::run_slice` alone. For everything else that brings us back from user mode, we'll print the numbers we received. Let's wait until we've seen the actual cause codes before we change how a child that faults should exit or how its parent can still wait for it. For now we'll keep the previous version's habit of shutting down on anything unexpected. That way it's easy to tell who's printing the new line.

## One Try per Boot, for Now

Open `kernel/core/dispatch.cpp` and change `void Kernel::run_slice(Process& current)` to look like this. We're still using `Print` and `Decimal` in the kernel's C++23 code, so there's no need to add a system call on the user side.

```cpp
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
            Require(false, "unexpected user trap");
            return;
        }
    }
}
```

Take a look at who `current` is. The scheduler has just picked this process, and we pass both the place where we save its registers and its `satp` to `RunUser`. When the call returns, our reference still refers to that very process. To print its ID, all we have to do is read `current.pid`. There's no guessing from the address it accessed. As we just saw last time, the same virtual address can turn up in any number of processes. How would that tell us which one it was?

I made a point of including the `return` in the timer branch here. If all you do is set the process to `kReady` and let execution continue, the timer's cause code obviously won't match `kUserEcall`, so we'll fall into the `else` below and report a fault. If the kernel prints an awfully large `cause` before you've even typed `fault`, go back and check the top bit and that `return`.

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target run
```

Wait for `cppos>` before typing `fault`. Once you're back in the terminal, you'll need to **run the `run` command above again** before you can type `fault kernel` at the new `cppos>` prompt. Boot again for the third try, this time with `fault text`. I've put the ends of all three boot logs together here, leaving out the OpenSBI banners in between.

```text
cppos> fault
fault: pid 3 cause 13 address 0
panic: unexpected user trap

cppos> fault kernel
fault: pid 3 cause 13 address 2149580800
panic: unexpected user trap

cppos> fault text
fault: pid 3 cause 15 address 65536
panic: unexpected user trap
```

Did you notice that the process ID is 3 all three times? We shut down after each try, so we started over with `init` as process 1 and `shell` as process 2. Naturally, the first external command got 3 again. If you slipped in an `ls` along the way, the number will have moved on. In the next article we'll be able to keep trying commands in a single boot. Have another look then and see what happens to that number.

## What Cause Code 13 Tells Us in Both Cases

Back in the terminal, let's write the addresses we got over the serial port in a different base. Our `Decimal` prints in decimal, but we've been using hexadecimal all along when looking at the page tables.

```bash
printf '0x%x\n' 0 2149580800 65536
```

```text
0x0
0x80200000
0x10000
```

Look up the 13 from the first two runs in the synchronous exception table for `scause` and you'll find `Load page fault`. The processor was executing a data load and couldn't translate the address or get past the page permission check. That doesn't necessarily mean there was no physical page allocated for the address. The first time, we never set up a mapping for address zero at all. The second time, `0x80200000` was kernel code we'd mapped on purpose. We just hadn't given user mode permission to read it. A load instruction faulted both times, so both cause codes are 13.

On the third run it's plainly the code page giving us trouble. Why didn't we get an instruction page fault, code 12? Because the processor had already fetched `sb`. What it was trying to do next was write a byte to `0x10000`. The entry for 15 reads `Store/AMO page fault`, and `Store` includes the ordinary store instruction we used here. The processor classifies the access it was trying to make at the time. It doesn't care whether we call that page a code page or a data page.

::: warning
We labeled `kTrap.value` as `address` only because for these particular page faults, in this QEMU setup, `stval` gave us the faulting virtual address. RISC-V also allows some platforms to set `stval` to zero in certain circumstances, and it can mean something else for a different exception. A zero on its own doesn't prove the program accessed address zero. Here we also know that zero is exactly what `fault` passed to `ProbeLoad`.
:::

If you still get 13 and address zero on the third try, check for a space after `fault` and a lowercase `t` at the start of the argument. If all three cause codes are right but you're still seeing `panic`, it's that temporary `Require(false, ...)` I left in there that's shutting us down. [Next time we'll use the process exit logic to handle the fault](./04-status.md) so the waiting shell gets a chance to run again.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="RISC-V ELF psABI: Procedure Calling Convention" url="https://riscv-non-isa.github.io/riscv-elf-psabi-doc/" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: sepc, scause and stval" url="https://docs.riscv.org/reference/isa/v20250508/priv/supervisor.html" />
</ReferenceCard>
