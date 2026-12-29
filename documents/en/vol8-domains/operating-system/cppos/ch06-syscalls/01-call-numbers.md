---
title: "Sharing System Call Numbers Between the Kernel and User Programs"
description: "Starting with the exit request from Station 5, we assign a number to write and use the registers to distinguish user requests from firmware calls."
chapter: 6
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch06-syscalls/01-call-numbers.md
  source_hash: db6950825394b008646f467d52df77ec07e40a55dbc0f6bf6635a8649d8a711c
  translated_at: '2026-12-29T06:23:52+00:00'
  engine: anthropic
  token_count: 2874
---

# Sharing System Call Numbers Between the Kernel and User Programs

Compare [the exit function we wrote last time](../ch05-elf/07-exit.md) with the kernel function that prints a character. Here are the calls from each one.

```cpp
// Inside Exit in user/runtime/runtime.cpp
rv64::Invoke(Call::kExit, code);

// Inside Put in kernel/drivers/console.cpp
rv64::Firmware(rv64::Service::kPutChar, static_cast<unsigned char>(byte));
```

We gave `kExit` the number 1. Look up `kPutChar` in `kernel/device/rv64/cpu.hpp` and would you believe it, that's 1 too. Stranger still, follow `Invoke` and `Firmware` down and both sides use `EnvironmentCall`. So why didn't the 42 our user program handed the kernel on exit last time print an asterisk on the serial port?

## Which Side Executed ecall

Go back to Bash and run the program from Station 5. If you changed `g_seed` to 41 last time, change it back to 40 and remove the experimental print statements in `boot/kernel.cpp` too.

```bash
cd ~/cppos-lab/mine
cmake --build build-05 --target run
```

Scroll up a few lines and look for the `MEDELEG` that OpenSBI printed. Here's what we got:

```text
Boot HART MEDELEG           : 0x0000000000f4b509
```

We've seen `scause` before. It tells the kernel what just happened. But how does the processor know who should handle this exception? We can read `medeleg` to see which exceptions Machine mode (M) delegates to Supervisor mode (S). Count the low bit as bit 0. Each exception number is also its bit position in this register. Executing `ecall` in User mode (U) raises exception 8, while the very same instruction in Supervisor mode raises exception 9. <RefLink :id="1" preview="Machine-mode exception delegation and environment calls from different privilege levels" />

Let's do the arithmetic in Bash. You can substitute the value you read for the number below.

```bash
d=0x0000000000f4b509
printf 'U: %d  S: %d\n' "$(( (d >> 8) & 1 ))" "$(( (d >> 9) & 1 ))"
```

```text
U: 1  S: 0
```

Look at `d >> 8`. We've shifted the original bit 8 into the low bit. A bitwise AND with 1 leaves only that bit. The expression on the right works the same way, only this time we take bit 9. With different firmware the whole number may differ from ours. We only care about bits 8 and 9.

Now we know bit 8 is 1. As soon as the user program executes `ecall`, the processor enters S mode and starts executing at `from_user`, the address in `stvec`. Our kernel reads 8 from `scause` before it interprets the user's `a7`. When a user program follows an agreed convention like this to make a request of the kernel, we call that request a system call.

Notice who writes `stvec`. Open `kernel/device/rv64/trap.S` and find two consecutive instructions in `RunUser`: `la t0, from_user` and `csrw stvec, t0`. Before we've even run the user program, the kernel has already set up the entry point for the trip back. What can the user program still decide? It can choose when to execute `ecall` and which arguments to bring along. We haven't let it choose where the first instruction in Supervisor mode lives.

If you've used function pointers, you might be tempted to give `Main` the address of the kernel's `Put` and jump straight there. An ordinary jump changes the address of the next instruction. One jump doesn't turn U mode into S mode. Look at the mapping `Space::create` sets up for kernel code. We gave it read and execute permissions, but no `kUser` for user access. Even if you work out the address of `Put`, the processor can't fetch its first instruction in U mode. If we casually added `kUser`, we'd make the entire kernel code region directly readable by user programs too. With `ecall` we don't have to make that concession. <RefLink :id="4" preview="Supervisor trap entry and user page access permissions" />

When the kernel itself wants to print a character, it's already in S mode. Since bit 9 was zero, this time the processor enters M mode and it's OpenSBI's turn to interpret `a7`. We're using the legacy SBI console service here. Number 1 means print the character in `a0`. <RefLink :id="2" preview="Legacy SBI Console Putchar has number 1" />

With OpenSBI 1.8.1 we found `legacy` under `Standard SBI Extensions` in the boot messages. Switch to the older OpenSBI 1.3 and even that line is gone. Don't spend all your time scrolling up. Look for `user image released` at the end of the serial output too. Follow the kernel's `Print` down to the `Put` we saw at the beginning. Those very characters came out courtesy of number 1! Only if you switch to firmware without the legacy interface will we need to write another way to print.

Think about the return trip too. After printing one character, the firmware needs to return to the S-mode kernel that made the request. Returning from a Machine-mode exception uses `mepc` and `mret`. What about the `sepc` we saved in `from_user`? That's the address left by the user program when it made its request. We'll need it when we decide to let the user program continue.

Last time we implemented only exit. How did we still get every character of `ELF entry: 42`? After each character, the firmware returned to the kernel. It was the kernel that asked the firmware for the next character too. The user program had already exited and never got a turn.

::: warning Matching numbers don't make the calls interchangeable
Move the kernel's `Put` into the user program and have it execute an `ecall` with number 1, and the processor still sees a request from U mode. Our kernel will take the character value as the exit status.
:::

## Putting the Vacant Number 0 to Work

Open `kernel/abi/syscall.hpp`, keep `#pragma once` and `<stdint.h>` at the top, and replace the original `enum class Call` as follows. We're changing `kReserved` to `kWrite`. The exit number from last time stays put.

```cpp
enum class Call : uintptr_t {
    kWrite   = 0,
    kExit    = 1,
    kInvalid = UINTPTR_MAX,
};
```

Remember how we handed 42 to the kernel? Just one number in `a0` did the job. But if we want the kernel to print 16 bytes of text, will a starting address alone do? If we only want the first five bytes of this line, reading to the end of the string would print too much. We need a length too.

| User request | Number in `a7` | `a0` on kernel entry | `a1` on kernel entry | `a0` on return to the user program |
| --- | --- | --- | --- | --- |
| `Write` | 0 | Address of the user buffer | Byte count | Number of bytes written on success, -1 on failure |
| `Exit` | 1 | Exit status | Unused | Doesn't return |

We chose these numbers ourselves. In `kernel/device/rv64/cpu.hpp` you can see `Invoke` move the call number to the fourth argument of an ordinary function. If we write `rv64::Invoke(Call::kWrite, address, 16)`, what we actually pass to the assembly function is equivalent to this:

```cpp
rv64::detail::EnvironmentCall(address, 16, 0, 0);
```

Under the RV64 integer calling convention, the first four arguments of this kind go into `a0` through `a3` in order. Open `kernel/device/rv64/cpu.S` again and you'll see why we have to move `a3` into `a7`. Ordinary function calls and our system call convention put the number in different places. <RefLink :id="3" preview="Registers for integer arguments and return values" />

```asm
EnvironmentCall:
    mv a7, a3
    li a6, 0
    ecall
    ret
```

Count along in `kernel/device/rv64/trap.hpp`. In `Arguments`, `first` and `second` line up with `a0` and `a1`. The intervening `third` and `reserved[4]` take up five slots, so we get `a7` from `call` at the end. Once again we can leave the assembly that saves the registers alone.

## Does Exit Still Work After Changing the Shared Header

Let's build the C++23 project in a new directory. We're still running the same `probe` as last time, so you should still see 42.

We just ran the kernel from `build-05`, but now we'll create `build-06`.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-06 -G Ninja
cmake --build build-06 --target run
```

```text
ELF: .data + .bss + stack argument verified
ELF entry: 42
user image released
```

## Running Both Number 1 Requests with 42

So far we've read the register settings. If, like us, you find a single hexadecimal number a little abstract, let's actually call `Firmware` from a user program. We'll deliberately give the two calls identical arguments too. Once both have run, count how many asterisks appear on screen.

We'll need the Station 5 `probe` again after the experiment. In Bash, save a copy of each of the two files we're about to change. We use `mktemp -d` to make a fresh empty directory under the lab directory, so even after several tries you won't overwrite your previous backup.

```bash
cd ~/cppos-lab/mine
mkdir -p ~/cppos-lab/lab/ch06
save=$(mktemp -d ~/cppos-lab/lab/ch06/numbers.XXXXXX)
cp boot/kernel.cpp user/diagnostics/probe.cpp "${save:?}/"
printf '%s\n' "$save" > ~/cppos-lab/lab/ch06/numbers.path
printf '%s\n' "$save"
```

Find the call to `RunUser` in `run_image` in `boot/kernel.cpp`. We want to see the register values just as it returns, so insert the following lines immediately after that call, before the definition of `kExpected`. We'll print the numbers with the kernel's existing `Decimal` and a single asterisk with the final `Put`.

```cpp
    Print("cause=");
    Decimal(kTrap.cause);
    Print(" call=");
    Decimal(static_cast<uintptr_t>(context.args.call));
    Print(" a0=");
    Decimal(context.args.first);
    Print(" a1=");
    Decimal(context.args.second);
    Print("\n");
    Put('*');
    Print("\n");
```

Use `cmake --build build-06 --target run` to take another look at the original `probe`. We got two more lines above the output from Station 5:

```text
cause=8 call=1 a0=42 a1=0
*
```

Don't change `Put` just yet. The 42 we read is still what `probe` got by adding 40 and 2. Printing an asterisk was the kernel's own decision. Look at the argument to `Put`. Even if `probe` calculated something else, we still told it to print `'*'`. In the encoding we're using, that character happens to be decimal 42.

Now temporarily replace all of `user/diagnostics/probe.cpp`. We've deliberately made the last `return` give us 7. If the user program really could ask the firmware to print an asterisk, our everyday experience calling functions tells us the next line, `return 7`, should run once the printing is done. In that case the kernel should get an exit status of 7, and the old `Require` that expects 42 should report an error.

```cpp
#include "user/runtime/runtime.hpp"
#include "kernel/device/rv64/cpu.hpp"

int Main([[maybe_unused]] const char* args) {
    rv64::Firmware(rv64::Service::kPutChar, 42);
    return 7;
}
```

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target run
llvm-objdump -d build-06/kernel-programs/probe.elf
```

```text
cause=8 call=1 a0=42 a1=0
*
ELF: .data + .bss + stack argument verified
ELF entry: 42
user image released
```

Count them. Why is there still just one asterisk? Stranger yet, we even removed the `.data` and `.bss` checks, and the terminal still has the nerve to say verification passed! Look back at the kernel's `Require`. All it can check is the trap cause, request number, and exit status. The kernel has no idea how the user program got that 42. We wrote that English message into the kernel for the Station 5 experiment. Once you change the user program, you can't take it as the result of this experiment anymore.

Here are the instructions in the user ELF file that have to do with 7. Look for `li a0, 0x2a` in your own file to locate the call.

```text
   1003c: 02a00513     li a0, 0x2a
   10040: 4685         li a3, 0x1
   10042: 4581         li a1, 0x0
   10044: 4601         li a2, 0x0
   10046: 00000097     auipc ra, 0x0
   1004a: fe8080e7     jalr -0x18(ra) <.text+0x2e>
   1004e: 451d         li a0, 0x7
```

The compiler really did generate instructions to return 7. The trouble is the jump before them. `0x10046 - 0x18` takes us to `EnvironmentCall` at `0x1002e`. Once its `ecall` gives the kernel control of the processor, the kernel still sees request number 1 from U mode. It handles the exit as we wrote it at Station 5 and reclaims the user pages. When would the user program ever get a chance to reach `0x1004e`?

Maybe you're thinking we shouldn't have written that `#include` in the first place. If we keep `kernel/device/rv64/cpu.hpp` away from user programs, can we stop them asking for whatever service they like? Look at the machine instructions above. Where's the header file when the processor executes them? A user program can set up registers however it likes. The type names `Service` and `Call` help C++ programmers use the two interfaces correctly at compile time. At runtime, it's the current privilege level and the exception delegation settings that send the two requests to different places.

## Trying a Request the Kernel Can't Handle Yet

Change the `Main` we just wrote one more time. Replace only the line that calls `Firmware` with the following and leave the `return 7` after it in place.

```cpp
    rv64::Invoke(Call::kWrite, 42, 16);
```

We're still using the same 42, only now it means take 16 bytes starting at address 42. You might ask why we'd dare pass that address when we haven't mapped page zero at all. Look closely. We're passing an integer. The user program itself hasn't read the contents at address 42. We're about to see what the kernel does with the address and length the user supplies.

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target run
```

```text
cause=8 call=0 a0=42 a1=16
*
panic: ELF entry
```

Compare `cause` now with the previous run. We changed the call number from 1 to 0, but the exception number the processor reports hasn't changed. All it reports is that the user program executed `ecall`. It doesn't check whether we've implemented the request in `a7`. The kernel did notice something wrong. The condition we put in `Require` last time was `context.args.call == Call::kExit`. This time even the number comparison fails. When would we get a chance to read from address 42?

If you got `cause=8 call=0 a0=16 a1=42`, check the last two arguments to `Invoke`. Both the address and the length use `uintptr_t`, so the compiler may not catch it if you reverse them. Once the kernel actually reads the text, that difference will matter quite a bit.

Restore both files from the backups you made earlier. Our modified `syscall.hpp` isn't in the backup, so this rebuild will keep the new `kWrite`.

```bash
cd ~/cppos-lab/mine
read -r save < ~/cppos-lab/lab/ch06/numbers.path
cp "${save:?}/kernel.cpp" boot/kernel.cpp
cp "${save:?}/probe.cpp" user/diagnostics/probe.cpp
cmake --build build-06 --target run
```

Once you see `ELF entry: 42` and the experimental asterisk is gone, let's revisit that address. If the user really does ask us to read from 42, how can the kernel tell if the user has permission to read there? Read on to see [which page table the kernel uses to find the text](./02-user-address.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Machine Trap Delegation Registers, Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="SBI v3.0: Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Supervisor-Level ISA: stvec and Sv39 page permissions" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
</ReferenceCard>
