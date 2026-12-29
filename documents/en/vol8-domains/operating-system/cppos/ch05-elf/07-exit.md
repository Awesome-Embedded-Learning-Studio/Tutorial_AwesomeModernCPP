---
title: "Our First Real User Program Exits and Hands 42 Back to the Kernel"
description: "We follow the user ELF file from its entry point to ecall, distinguish the entry address, exit call number, and return value, and check that the kernel really picks up a changed user program."
chapter: 5
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch05-elf/07-exit.md
  source_hash: b5a65e03be728da0dbe88d46d315e3d1d636946758e9f568d5fd5781bf43b786
  translated_at: '2026-12-29T06:25:28+00:00'
  engine: anthropic
  token_count: 2862
---

# Our First Real User Program Exits and Hands 42 Back to the Kernel

[We just put `0x7fff80` in `a0`](./06-stack-argument.md). How is the kernel supposed to read 42 from the very same register when the program exits? Open `boot/user.cpp`. All we wrote in `UserStart` was `Exit(Main(args));`. We didn't even mention a register by name.

## How Often a0 Changes Between Entry and Exit

Look at the user program's disassembly in the terminal. Don't go looking for `UserStart` in the outer `kernel.elf`. We put the whole user file in the kernel's read-only data region, so to see the instructions inside it we still have to pass `probe.elf` itself to `llvm-objdump`.

```bash
cd ~/cppos-lab/mine
llvm-readelf -h build-05/kernel-programs/probe.elf
llvm-objdump -d build-05/kernel-programs/probe.elf
```

We added `-s` to the user program's link options in the first article, so what we see here is `.text` and offsets within the section. Look up the entry point in your own file header. Here are the instructions we found at ours:

```text
0000000000010000 <.text>:
   10000: 1141         addi sp, sp, -0x10
   10002: e406         sd ra, 0x8(sp)
   10004: 00000097     auipc ra, 0x0
   10008: 034080e7     jalr 0x34(ra) <.text+0x38>
   1000c: 00000097     auipc ra, 0x0
   10010: 008080e7     jalr 0x8(ra) <.text+0x14>
```

Sure enough, the first instruction subtracts 16 from `sp`, and the second uses `sd` to save the eight bytes of `ra` on the new stack. Next, start with the address of `auipc`, `0x10004`, and add the `0x34` from `jalr`. We land right at `0x10038`. Not one instruction has overwritten `a0` along the way, so the argument address we put there is still in place.

When `Main` returns to `0x1000c`, do the calculation again and you'll find the next call goes to `0x10014`. Oddly enough, there's no instruction in between to pass an argument to `Exit` either. Under our calling convention, `Main` returns its integer in `a0`, and `Exit` happens to take its first argument from `a0` too. <RefLink :id="1" preview="a0 can pass an argument or return an integer" />

How do we know that jumping to `0x10038` takes us into `Main`? Scroll down to that address. The first condition in our `if` is `g_result != 0`, so we should find a read from `0x11004`.

```text
   10038: 85aa         mv a1, a0
   1003a: 00001617     auipc a2, 0x1
   1003e: fca62683     lw a3, -0x36(a2)
   10042: 4505         li a0, 0x1
   10044: c291         beqz a3, 0x10048 <.text+0x48>
   10046: 8082         ret
```

Start at the address of `auipc`, `0x1003a`, add `0x1000`, then subtract the `0x36` from `lw`. Do you get exactly `0x11004`? This `lw` loads four bytes into `a3`. The `li` right after it is curious. We haven't finished comparing yet, so why put the return value 1 in `a0` already? Look at the next line. If we didn't zero `.bss` properly and `a3` is nonzero, the processor falls straight through to `ret`. Only if we read zero does `beqz` take us to `0x10048` to check the argument.

```text
   10048: 0005c683     lbu a3, 0x0(a1)
   1004c: 03200713     li a4, 0x32
   10050: fee69be3     bne a3, a4, 0x10046 <.text+0x46>
   10054: 0015c583     lbu a1, 0x1(a1)
   10058: f5fd         bnez a1, 0x10046 <.text+0x46>
```

But if `a0` already holds 1, where do we find the argument address? Look back at the very first instruction in `Main`, `mv a1, a0`. It saved the address in `a1` long ago. The two `lbu` instructions read the first two bytes of the string, which we can check against the `32 00` we read last time. If the first byte isn't `0x32` or the next one isn't zero, we're back at `0x10046` for `ret`.

```text
   1005a: 00001517     auipc a0, 0x1
   1005e: fa652503     lw a0, -0x5a(a0)
   10062: 0509         addi a0, a0, 0x2
   10064: fca62523     sw a0, -0x36(a2)
   10068: fca62503     lw a0, -0x36(a2)
   1006c: 8082         ret
```

Work out `0x1005a + 0x1000 - 0x5a` and there's `g_seed` at `0x11000` again! This `lw` reads 40. By the time we reach `0x10062`, we know the first character can only be `'2'`, so the compiler here just added 2 directly. Look at `sw` and the `lw` right next to it. They use the same address we used earlier for `g_result`. We write 42 back to the spot we zero-filled at load time, then read it from there into `a0` before returning.

Now go back to the exit function starting at `0x10014`. We've included the lines that pass the arguments too, so when we reach `mv a7, a3` we know where that 1 came from.

```text
   1001a: 842a         mv s0, a0
   1001c: 4685         li a3, 0x1
   1001e: 8522         mv a0, s0
   10020: 4581         li a1, 0x0
   10022: 4601         li a2, 0x0
   10024: 00000097     auipc ra, 0x0
   10028: 00a080e7     jalr 0xa(ra) <.text+0x2e>
   1002c: bfc5         j 0x1001c <.text+0x1c>
```

In `Exit` we save 42 in `s0` temporarily, then put it back in `a0` when we call `EnvironmentCall`. Exit request number 1 is the fourth argument, which is why you see `a3` here. Only when we jump to `0x1002e` do we reach the assembly we read in the first article.

```text
   1002e: 88b6         mv a7, a3
   10030: 4801         li a6, 0x0
   10032: 00000073     ecall
   10036: 8082         ret
```

Just before `ecall`, the exit number has moved from `a3` to `a7`, while `a0` still holds 42. This time we stop at the exit request, so we never get to the `ret` below it. We'll need that `ret` at the next station when we want a system call to return.

## How the Kernel Knows the User Really Asked to Exit

Open `kernel/device/rv64/trap.hpp`, add `#include "kernel/abi/syscall.hpp"` just below `#include <stdint.h>`, and replace the entire original `struct Arguments` with the following. Change only the last member's type. Keep all the `static_assert` checks on register offsets below it.

```cpp
struct Arguments {
    uintptr_t first;
    uintptr_t second;
    uintptr_t third;
    uintptr_t reserved[4];
    Call      call;
};
```

We chose `uintptr_t` as the underlying type of `Call`. The existing `trap.S` still saves `a7` in slot 17, and now C++ can compare `context.args.call` directly with `Call::kExit`. But how can we tell just from this 1 that the program reached `ecall`? If the user program came back because it read the wrong address, even a 1 sitting in `a7` by chance wouldn't make it a normal exit. We also have to check the processor's `scause`. An environment call from User mode has exception number 8. <RefLink :id="2" preview="Using scause in Supervisor mode to distinguish a user environment call from a memory access exception" />

Replace all of `boot/kernel.cpp`, which we used temporarily to report the size in the first article. Write the next two blocks back to back. We'll pause in the middle to see what happens when `RunUser` returns.

```cpp
#include <stdint.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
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
    Require(LoadUser(space, context, kPrograms[0].image, "2"), "ELF load");
    Require(context.args.first == context.sp, "stack argument");
    const auto          kTrap     = RunUser(&context, space.satp());
```

Look again at `RunUser` from the last station. We put `0x10000` from the file header in `context.pc`, and the assembly takes the address from there and writes it to `sepc`. Only after switching `satp` to the value for the new page table and executing `sfence.vma` and `fence.i` do we load the user registers and execute `sret`. The processor starts fetching instructions at the `0x10000` we just disassembled. We never have to tell `RunUser` which file the address came from.

When we get back to `from_user` from `ecall`, `user_registers sd` saves the user registers in `context`. But there's a `csrr a0, scause` near the end. Doesn't that overwrite 42 again? Good thing we saved it earlier. We read the trap cause and extra information from `kTrap`, the result of `RunUser`, but we look in `context.args.first` for the 42 from the user program's exit. Keep writing below.

```cpp
    constexpr uintptr_t kExpected = 42;
    Require(kTrap.cause == rv64::kUserEcall && context.args.call == Call::kExit &&
                context.args.first == kExpected,
            "ELF entry");
    Print("ELF: .data + .bss + stack argument verified\nELF entry: ");
    Decimal(context.args.first);
    Print("\n");
}
}

extern "C" void KernelMain() {
    run_image();
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Print("user image released\n");
    Shutdown();
}
```

Notice the closing brace of `run_image`. By the time we're back in `KernelMain`, the local `Space` has already returned the page table and user pages to the pool. We check `available()` outside the function and should count all 256 original pages again. Put the check at the end of `run_image` and the local `Space` hasn't been destroyed yet, so the check reports `leaked tree`.

## Booting the Kernel in QEMU

Replace the entire original `set(expected ...)` at the start of `test/boot.cmake`. Keep the checking code from Station 4 and change only the text it should find in order.

```cmake
set(expected
    "ELF: .data + .bss + stack argument verified"
    "ELF entry: 42"
    "user image released")
```

In the same terminal, use `run` to start the ordinary kernel. When the virtual machine shuts down and you're back in Bash, use `check` to run the host tests and both virtual machine boots together.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-05 -G Ninja
cmake --build build-05 --target run
cmake --build build-05 --target check
```

Here's what we saw after the OpenSBI output:

```text
ELF: .data + .bss + stack argument verified
ELF entry: 42
user image released
```

That `ELF entry: 42` is easy to misread. If you think `Decimal` converted the entry address to decimal, convert the `0x10000` from the beginning and we'd expect to see 65536. But we passed `context.args.first` to `Decimal`, so what we're printing is the 42 the user program handed the kernel on exit. Even the English message at the very top came from the kernel. All our user program did was pass back an integer with one `ecall`.

Check the names listed by `check`. Besides `host.pages`, `host.space`, and the new `host.elf`, look for both boots, `rv64.kernel` and `rv64.kernel_ubsan`. The latter enables undefined behavior checks in both the kernel and the user program. Here are our results:

```text
100% tests passed out of 5
```

If you see `panic: ELF load`, we haven't reached `RunUser` yet. Try both [`parse` to check the file](./04-validate.md) and [`stack` to check the startup argument](./06-stack-argument.md). Once you've fixed the loading problem, try `run` again. By `panic: ELF entry`, we've already returned from `RunUser`. But that `Require` compared three numbers at once. Can you tell from here which one was wrong?

## Will the Kernel Pick Up a Change to Just the User Program

Even if all five tests passed, let's print the numbers `Require` compares. We'll change just one number in the user program in a moment and compare the output before and after. Leave the initial value of `g_seed` at 40 for now and find the call to `RunUser` in `boot/kernel.cpp`. Add these six lines immediately after it, before the definition of `kExpected`:

```cpp
    Decimal(kTrap.cause);
    Print(" ");
    Decimal(static_cast<uintptr_t>(context.args.call));
    Print(" ");
    Decimal(context.args.first);
    Print("\n");
```

Save the file and go back to the terminal. Let's run once with the original user program:

```bash
cmake --build build-05 --target run
```

We got an extra line, `8 1 42`, above the original three lines of output. Here 8 is the exception number the processor reports to the kernel, 1 is the number we assigned to the exit request, and only the last number, 42, is the value `Main` calculated.

If you're still getting `panic: ELF entry`, work from left to right. If the first number isn't 8, go back to [the trap entry point from the last station](../ch04-user-trap/06-ecall.md) and check `scause` and `sepc`. If you get 8 but the second number isn't 1, follow `Exit` down and see what's in `a7` just before `ecall`.

What if you get `8 1 1`? Look back at the early return conditions in `Main` and check the initial value of `g_result` and the two bytes in the argument. Fix the problem and run the commands above again. Wait until you see `8 1 42` and the original three lines of output before changing the user program.

In `user/diagnostics/probe.cpp`, change the initial value of `g_seed` from 40 to 41. Keep the 42 the kernel expects, and don't edit `images.S` by hand. This time scroll up a little in the terminal to see what was rebuilt before QEMU started.

```bash
cd ~/cppos-lab/mine
cmake --build build-05 --target run
```

Here are the first five lines from our build output this time:

```text
[1/6] Building CXX object CMakeFiles/kernel_app_probe.dir/user/diagnostics/probe.cpp.o
[2/6] Linking CXX executable kernel-programs/probe.elf
[3/6] Generating kernel-programs/images.S
[4/6] Building ASM object CMakeFiles/kernel.dir/kernel-programs/images.S.o
[5/6] Linking CXX executable kernel.elf
```

We changed `probe.cpp`, so of course we have to recompile it and link a new `probe.elf`. But open `build-05/kernel-programs/images.S` and look at the `.incbin` after `data_probe`. It still points to the same filename. Why repeat the assembly step too?

Because we asked the assembler to read the file contents. When it assembled `images.S`, it put the bytes of `probe.elf` into `images.S.o`. The kernel links against that copy in the object file. Even if you replace `probe.elf` on disk, the old object file still holds 40. And when we start QEMU, all we give it is `kernel.elf`. How would the kernel know you changed another file in the terminal? <RefLink :id="3" preview=".incbin inserts the file contents unchanged at the current position at assembly time" />

Go back to `cmake/rv64.cmake` and find the `add_custom_command` whose `OUTPUT` is `images.S`. Besides `images.in`, we listed the user program target names in `DEPENDS` via `${programs}`. Relinking `probe.elf` makes the build tool run our copy command again to write the contents of `images.in` to `images.S`. Look at the fourth line. We've assembled `images.S.o` again, so this time it's the new contents that get linked into the kernel. <RefLink :id="4" preview="An executable target in DEPENDS also creates a file-level dependency" />

Now look further down at this run's serial output:

```text
8 1 43
panic: ELF entry
```

We got the right trap cause and exit number this time, but the result changed to 43. If you still see 42, let's look at just the user file's data segment.

```bash
llvm-objdump -s -j .data build-05/kernel-programs/probe.elf
```

Convert 41 to hexadecimal and we get `0x29`, so the first four bytes should be `29 00 00 00`. If the new initial value is already there but the kernel still prints the old result, check the command that generates `images.S`. Add the missing `${programs}` to `DEPENDS`, then configure and build again.

::: warning Restore the project after the experiment
Change `g_seed` back to 40, remove the six temporary print lines, and keep the original `Require`. Run the command below again and wait for all five tests to pass before writing more code.
:::

```bash
cmake --build build-05 --target check
```

Right now our program exits the moment it asks the kernel for help. What if we'd just like the kernel to print a few characters and then let us keep running? When we [write system calls at Station 6](../ch06-syscalls/index.md), we'll have to get the processor to resume at the instruction after `ecall`.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: Supervisor Cause Register" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="3" author="GNU Binutils" title="Using as: .incbin" url="https://sourceware.org/binutils/docs/as/Incbin.html" />
  <ReferenceItem :id="4" author="Kitware" title="CMake: add_custom_command" url="https://cmake.org/cmake/help/latest/command/add_custom_command.html" />
</ReferenceCard>
