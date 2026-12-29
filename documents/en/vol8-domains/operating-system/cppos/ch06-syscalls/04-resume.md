---
title: "Returning from a System Call at the Instruction After ecall"
description: "We put RunUser in a loop and compare register traces in QEMU when we forget to update pc and when we lose the return value."
chapter: 6
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch06-syscalls/04-resume.md
  source_hash: 4ff1b8f15d39ead832daafb8631b5eae11f969284cb754b91bbaef58d560a32b
  translated_at: '2026-12-29T06:14:16+00:00'
  engine: anthropic
  token_count: 3150
---

# Returning from a System Call at the Instruction After ecall

Let's give our user program a simple true-or-false question. We'll ask the kernel to write `OK` and a newline. If `Write` comes back and tells us it wrote three bytes, the program exits with 0. What do you think? If we can already see `OK` on the terminal, could we still get this question wrong?

[Last time we wrote `WriteConsole`](./03-write.md). Once it prints three bytes, it can return a `long` to its caller. But its caller is a C++ function in the kernel. The user program still waiting for the result doesn't even use the same stack we do. How do we send that 3 back?

## Which Function Hasn't Returned When `RunUser` Returns

Open `boot/kernel.cpp` and find `const auto kTrap = RunUser(&context, space.satp());` from Station 5. Look below it. The `Require` that checks the exit number clearly comes after `RunUser` returns. Did we also check it before returning? Open `kernel/device/rv64/trap.S` and read from `from_user` all the way to the final `ret`. Which instruction checks whether the user wants to exit?

You won't find such a check. Whenever we trap into the kernel from User mode and finish running this assembly to save the context, we come back to the call site of `RunUser`. Whether the user program writes a character, asks to exit, or even reads an unmapped address, we come back here. To find out what happened, we need the returned `Trap`.

Let's put together what happens around `ecall`. When the user program calls `EnvironmentCall`, the ordinary function return address is already in the user's `ra`. At `ecall` the processor writes **the address of `ecall` itself** to `sepc`, writes the exception cause to `scause`, and enters S mode at the entry point we set up. It hasn't executed the following `ret` or saved the user registers in `Context` for us. <RefLink :id="1" preview="ECALL saves the address of the instruction that raised the exception" />

Read `user_registers sd` in `from_user` alongside these last few lines. The assembly macro has already saved the user's `ra`, `sp`, `a0`, and other registers, so the following lines can safely use the registers with those same names.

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

Look at `ld sp, 0(t6)`. We recover the kernel stack pointer from the start of `Context`. `kernel_registers ld` restores the kernel's own `ra` too, so the `ret` here returns to the kernel. Register `a0` now holds `scause`, but we can still read the address the user just supplied from `context.args.first`. One is a register the processor is using right now. The other is a value saved in memory.

Here's what we like about this arrangement. Every time we call `Put`, we put a character in `a0` for the firmware. But we can use `a0` dozens of times without changing the user address saved in memory. So how does the user get the 3 that `WriteConsole` returns? We have to put it in the spot where we saved the user's `a0` ourselves.

## Taking the Same Program Through RunUser Again

Open `kernel/device/rv64/cpu.hpp` and find `kUserEcall` in `namespace rv64`. Add this line just after its definition:

```cpp
inline constexpr uintptr_t kEcallBytes = 4;
```

The 4 here is the size of the `ecall` instruction in bytes. Our compiler options allow compressed instructions, and you'll see plenty of two-byte instructions in the disassembly. We'll use this constant only for a confirmed `ecall`. In a moment we'll check it against adjacent addresses in the user program.

Open `boot/kernel.cpp` again. Find the line near the top that includes `console.hpp` and add the header declaring `WriteConsole` just below it:

```cpp
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
```

Keep the enclosing anonymous namespace and the `KernelMain` below it. Replace just the whole `run_image` function with this:

```cpp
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
```

We've put `RunUser` inside a loop but left `LoadUser`, which loads the program, outside. When we've just loaded the ELF file, `context.pc` is the entry point from the file header and there's an empty string on the user stack. Once the user program has run for a while, the stack it's used and the data it's written are still in the original pages. Reload into a fresh `Space` on every iteration and we'd lose the changes the user program made. Keep the same `Space`, though, and our current `LoadUser` will see `space.satp() != 0` and refuse to load a second time into an address space with existing mappings.

Every time we return from `RunUser`, we have to check `cause`. If you see `panic: unexpected trap`, try adding `Decimal(kTrap.cause);` and `Print("\n");` temporarily just above `Require`. Run again. What number do you see? If it's 13, the user program hit a load page fault. We should compare `kTrap.value` with the user's memory access instruction. A zero in `a7` alone doesn't let us treat it as a write request. Remove the temporary print statements when you're done. <RefLink :id="2" preview="Exception codes in scause, stval, and sepc" />

Look at the exit branch next. This time we expect an application to return zero on a normal exit. Anything else makes the experiment report an error. A user program that calls `Exit` won't get the processor again, so we use `return` to leave `run_image`. We don't even need to change `pc`. By the time we get back to `KernelMain`, the local `space` has released the pages it managed. Our old page pool check still works nicely.

For any request other than exit, we owe the user a reply. For a write we pass the original address in `args.first` and length in `args.second` to `WriteConsole`. Once it has a result, we overwrite `args.first` with it. If the user supplied a number we haven't implemented, we put back -1. Either way we have to add 4 to `pc`, or the user program won't even get a chance to receive an error.

You may have noticed a small type question. `args.first` is a `uintptr_t`. How do we store -1? We're using the LP64 configuration on RV64. What we write is the largest 64-bit unsigned integer, with every bit set to 1. When we restore the registers we load those 64 bits unchanged. On the user side `EnvironmentCall` is declared to return `long`, which on this target reads those bits as -1. Print the saved unsigned value with `Decimal` in the kernel and you'll see a very large positive number. <RefLink :id="3" preview="C++ integer conversions use a modulus determined by the destination type's bit width" />

## Where sret Goes This Time

Follow the loop back to `RunUser` in `trap.S` and see how the following lines use `context.pc`. We write the `context.pc` in memory back to `sepc`. Now we know which user instruction to execute next.

```asm
    ld t0, CTX_PC(a0)
    csrw sepc, t0
    li t0, SSTATUS_SPIE
    csrw sstatus, t0
    csrw satp, a1
    sfence.vma
    fence.i
    mv t6, a0
    user_registers ld
    ld t6, CTX_T6(t6)
    sret
```

We set only `SPIE` in the value we write to `sstatus`. The `SPP` bit that selects the return privilege level is zero, so `sret` takes us back to U mode. Once the user page table is active again, `user_registers ld` loads our updated return value into `a0`. Look at `sret` again. It resumes execution at the address in `sepc`. It doesn't add another 4 to the address for us. <RefLink :id="2" preview="SRET returns to User mode when SPP is zero" />

Only once we're back in the user program do we execute the `ret` at the end of `EnvironmentCall`. This `ret` uses the restored user `ra`, so the user code that says `Write(...) == 3` finally gets to do the comparison.

## Letting probe Tell Us the Result

Keep the original `probe` for now and run it once in Bash. We haven't changed the text the test looks for, so we'll use only `run` this time.

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target run
```

```text
panic: user exit
```

There we are. We've barely changed the exit branch and already we get an error. We changed the argument to `LoadUser` from `"2"` to `""`, so the original `probe` returned 1 when it checked `args[0]`. Back up that little program outside the project, then temporarily replace all of `user/diagnostics/probe.cpp` with this experiment.

```bash
cd ~/cppos-lab/mine
mkdir -p ~/cppos-lab/lab/ch06
cp -n user/diagnostics/probe.cpp ~/cppos-lab/lab/ch06/probe-original.cpp
```

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    return Write("OK\n", 3) == 3 ? 0 : 1;
}
```

To see how many times we enter User mode, add `unsigned count = 0;` just above `for (;;)` in `run_image` and `Require(++count <= 2, "third entry");` as the first line of the loop body. As we've written it, we should go in once to write `OK` and a second time to compare the result and exit. On the third attempt we'll stop the kernel. Also add these lines just below `auto& args = context.args;`:

```cpp
        Print("pc=");
        Decimal(context.pc);
        Print(" call=");
        Decimal(static_cast<uintptr_t>(args.call));
        Print(" a0=");
        Decimal(args.first);
        Print("\n");
```

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target run
llvm-objdump -d build-06/kernel-programs/probe.elf
```

Here's our serial output:

```text
pc=65598 call=0 a0=65638
OK
pc=65598 call=1 a0=0
user image released
```

Why is `pc` identical both times? Didn't we just add 4? Use `printf '%x\n' 65598` in Bash to convert decimal to hexadecimal. We found `0x1003e` in the disassembly. The location in your build may differ, so go by your own output.

```text
   1003a: 88b6         mv a7, a3
   1003c: 4801         li a6, 0x0
   1003e: 00000073     ecall
   10042: 8082         ret
```

Now this is interesting. We first trap at `0x1003e`, add 4 to the saved address, and go back to execute `ret` at `0x10042`. After `Main` compares the result and returns zero, `UserStart` calls `Exit`. `Exit` goes through the very same `EnvironmentCall`, so naturally we trap at `0x1003e` again. But this time `call` has changed to 1. There's the zero the user program handed back only after doing the comparison.

## Getting the Position and the Result Wrong in Turn

::: warning Keep the Require that limits the number of entries
Next we'll deliberately send the user program back to the original instruction. Without the limit it would trap into the kernel over and over. If you forgot the limit and already started the program, use `pgrep -af qemu-system-riscv64` in another terminal to verify the process ID for this run of `build-06/kernel.elf`. Run `kill` only on the process you've verified. Add the limit before trying again.
:::

Comment out just `context.pc += rv64::kEcallBytes;` and run `cmake --build build-06 --target run` again. We saw `OK` only once this time:

```text
pc=65598 call=0 a0=65638
OK
pc=65598 call=0 a0=3
panic: third entry
```

Look at the 3 in the second trace line. We've already put the result of the first write back into `a0`, but the user program never reached the `ret` that follows. It executed `ecall` again on the spot, so the kernel took 3 as the next address to read from. We haven't mapped page zero, so of course the second write failed. If you only counted how often `OK` appeared, you'd never notice we hadn't changed `pc`.

Restore the line that adds 4. This time just remove the reference marker in `auto& args = context.args;`, leaving `auto args = context.args;`. Here's what we got:

```text
pc=65598 call=0 a0=65638
OK
pc=65598 call=1 a0=1
panic: user exit
```

This time we really did return to the user program. It even sent the exit request, but the exit status changed to 1. We wrote 3 to a local copy, while `RunUser` restored the old address still in `context`. The user program compared address 65638 with 3. Of course they weren't equal. That's how we got the question at the beginning wrong.

Restore `auto&` and remove the declaration of `count`, the `Require` limiting the number of entries, and the seven print lines. On the next `run` you should see `OK` followed by `user image released`.

## Which of the Two Addresses Gets Us Back to Main

Take a look at the lines in `probe.elf` that call `Write` too. We want to get back to `Main` for the comparison, but the kernel only changed `pc` to `0x10042`. Where did the address of the instruction waiting to do the comparison in `Main` come from?

```text
   10048: 00000517     auipc a0, 0x0
   1004c: 01e50513     addi a0, a0, 0x1e
   10050: 458d         li a1, 0x3
   10052: 00000097     auipc ra, 0x0
   10056: fc2080e7     jalr -0x3e(ra) <.text+0x14>
   1005a: 1575         addi a0, a0, -0x3
   1005c: 00a03533     snez a0, a0
```

Work out the first two instructions. `0x10048 + 0x1e` gives `0x10066`, exactly the 65638 we read earlier in decimal. The next instruction loads 3 into `a1` too. Here we see both arguments to `Write`: the address of the text and the number of bytes to write.

Now look at the `jalr` at `0x10056`. It leaves the address of the next instruction, `0x1005a`, in `ra` before we jump to `0x10014`. Let's scroll back up a little:

```text
   10014: 4601         li a2, 0x0
   10016: 4681         li a3, 0x0
   10018: 00000317     auipc t1, 0x0
   1001c: 02230067     jr 0x22(t1) <.text+0x3a>
```

We still have to prepare the third argument and the number, so both `a2` and `a3` get zero. But this time the compiler calculates the jump address in `t1`, and at the end you see `jr`. It doesn't write a new return address to `ra`. Since all `Write` wants to do is pass the result straight back, the code we got in this build lets `EnvironmentCall` return directly to `Main`, saving a trip back through `Write`. With different compiler options you may see a few extra ordinary function calls in between. That's fine. We're working from the file above.

When the user program executes `ecall`, the saved `context.ra` is still `0x1005a`, while `context.pc` is `0x1003e`. Write both `ra` and `pc` down on paper. Add 4 only to `pc` and we get `0x10042`. `sret` sends us to `0x10042`. Only then does the user program's own `ret` follow `ra` back to `0x1005a`. Our kernel doesn't have to disassemble `Main` or count how many levels of functions the user called.

Look back at `0x1005a`. We subtract 3 from the return value, then `snez` sets `a0` to 1 for a nonzero difference or zero for a zero difference. Remember the exit status of 1 we saw when we removed the reference? The user program was calculating 65638 minus 3. That certainly wasn't zero.

## When the User Program Supplies an Unfamiliar Number

We've tried a normal write and exit. What if you deliberately put a number we haven't assigned in `a7`? Look at the conditional expression in `run_image`. When we don't find `kWrite`, we just put back -1. Isn't changing `pc` for a call we've never implemented a little redundant?

Make sure you've removed the entry limit above, then temporarily replace `user/diagnostics/probe.cpp` with the following program. We need to enter User mode three times now. Forget to remove the limit and you'll see the familiar `panic: third entry` before the third entry even happens.

```cpp
#include "user/runtime/runtime.hpp"
#include "kernel/device/rv64/cpu.hpp"

int Main([[maybe_unused]] const char* args) {
    if (rv64::Invoke(Call::kInvalid) != -1) {
        return 1;
    }
    if (Write("OK\n", 3) != 3) {
        return 2;
    }
    return 0;
}
```

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target run
```

```text
OK
user image released
```

We've arranged the output to come after the error code check, so as soon as you see `OK`, you know that although the first request failed, the user program still got -1 and could go on to make a normal request. If we only added 4 for requests we recognized, the program wouldn't even get to call `Write` later. Don't try removing the addition this time. We've already removed the entry limit.

Let's distinguish an unknown number from `unexpected trap` once more. In the first case the user program executed an `ecall` we recognize. We just don't offer the requested service, so we can report an error by convention. In the second case, even the instruction that caused the exception might not be `ecall`. If a memory read faults and you casually add 4 to the saved address, you might not land on the next instruction, and you haven't given the register waiting for the read result a meaningful value either. For now our little kernel reports an error and shuts down.

You can leave `probe` as it was when we just verified the error return. Next we'll retire this temporary `probe` and [bring in hello for real](./05-hello.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint, Trap-Return Instructions" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: sstatus, sepc, scause and stval" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="3" author="ISO C++ Working Group" title="C++ working draft: Integral conversions" url="https://eel.is/c++draft/conv.integral" />
</ReferenceCard>
