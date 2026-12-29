---
title: "Laying Out Registers in a Context Structure with the Kernel Stack Pointer in Slot 0"
description: "We write Context in C++23, check the byte offsets our assembly will use at compile time, and give the user program a stack of its own."
chapter: 4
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
  source: documents/vol8-domains/operating-system/cppos/ch04-user-trap/03-context.md
  source_hash: 1a8d413a916024d272af0eb41049202cb36f43789fe662b1c0db7d17cfa00fc4
  translated_at: '2026-12-29T06:19:14+00:00'
  engine: anthropic
  token_count: 1869
---

# Laying Out Registers in a Context Structure with the Kernel Stack Pointer in Slot 0

Take a look at [the program we wrote last time](./02-probe.md). The very first thing the user program does is set `a0` to `42`. What if `a0` happened to hold a pointer we needed right then?

Usually when we call a function in C++, the compiler takes care of that for us. If you have a local variable you still need after the function returns, for example, the compiler can put it on the caller’s stack or choose a register the called function has to restore. But the user program we wrote last time doesn’t even have a `ret`. Why would we count on it to restore the kernel’s registers for us?

## We still want it to look like a function call from C++

We’d like to write a line like this in `KernelMain`. Don’t put it in the project just yet. Let’s see what we’re missing on either side of the call.

```cpp
const auto kTrap = RunUser(&context, space.satp());
```

When we enter `RunUser`, we’re on the kernel stack, and `ra` holds the address for returning to `KernelMain`. The user program will need its own `ra` in a moment, so let’s have `RunUser` put the kernel’s return address and the other registers we’ll need to restore on the kernel stack. But the user program needs its own stack too. If the only place we save the kernel stack pointer is on the kernel stack itself, how will we find that stack again once we’ve switched `sp` to the user stack pointer?

We’ll set up a separate C++ object to record the instruction address and the values of the integer registers when the user program stops. If we ever want to resume it, we can load the saved values back in. The state we need to resume execution is what we usually call the context. Our current program will finish in one go, so we’ll use the context the other way around and fill in the initial values it needs for its first run.

You might be wondering whether this object, as a local variable of `KernelMain`, is still on the kernel stack too. It is. We’ll need another register the user program can’t modify to hold the object’s address. With that address, we can find the kernel stack pointer saved inside the object.

We’ll lay things out in RV64 integer register order, from `x0` through `x31`. But try writing a number to `x0`. Next time you read it, you’ll still get zero. So we don’t have to save the user’s `x0` at all. That leaves slot 0 free for the kernel. <RefLink :id="1" preview="Standard integer register numbers, aliases, and preservation requirements across calls." />

## Letting assembly find a0 by number

Create a header in your terminal. We’ll write it in two parts. The first fixes the positions of the registers in memory.

```bash
cd ~/cppos-lab/mine
```

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

struct Arguments {
    uintptr_t first;
    uintptr_t second;
    uintptr_t third;
    uintptr_t reserved[4];
    uintptr_t call;
};

struct Context {
    uintptr_t kernel_sp;
    uintptr_t ra;
    uintptr_t sp;
    uintptr_t gp;
    uintptr_t tp;
    uintptr_t temp[3];
    uintptr_t saved[2];
    Arguments args;
    uintptr_t saved_high[10];
    uintptr_t temp_high[4];
    uintptr_t pc;
};
```

We suggest writing `0 1 2 3 4` on paper right now, then putting the corresponding member name below each number: `kernel_sp`, `ra`, `sp`, `gp`, and `tp`. The last two, `gp` and `tp`, are the global pointer and thread pointer respectively. Our user program doesn’t need them yet. Count past three temporary registers and two registers that must be preserved across calls and you reach `x10`, whose alias is `a0`.

Now count through `Arguments` too. The first three members, `first`, `second`, and `third`, correspond to `a0`, `a1`, and `a2` in that order. We’ve left four slots in the middle for `a3` through `a6`, and `call` at the end corresponds to `a7`. Later we’ll be able to find the call number supplied by the user program here. Our current program doesn’t set `a7`. Don’t look in `call` for exception number 8. That’s the trap cause the processor reports.

After that we still have `s2` through `s11` and `t3` through `t6`. Notice that `s0` and `s1` come before `args` but the rest come after it. The register numbers behind those aliases aren’t consecutive to begin with, so we’d rather write a couple of extra arrays. That way our assembly can just multiply a register number by 8 to get its offset. The final `pc` isn’t one of those 32 registers. We put it at offset `32 × 8 = 256`.

That all works out on paper, of course. But once the C++23 compiler has laid out the members, did it really put `args` 80 bytes from the start? Add the following at the end of the same header:

```cpp
inline constexpr size_t kRegisters             = 32;
inline constexpr size_t kFirstArgumentRegister = 10;
inline constexpr size_t kCallRegister          = 17;
static_assert(offsetof(Context, pc) == kRegisters * sizeof(uintptr_t));
static_assert(offsetof(Context, args) == kFirstArgumentRegister * sizeof(uintptr_t));
static_assert(offsetof(Context, args) + offsetof(Arguments, call) ==
              kCallRegister * sizeof(uintptr_t));

struct Trap {
    uintptr_t cause;
    uintptr_t value;
};

extern "C" Trap RunUser(Context* context, uintptr_t satp);
```

When we use `offsetof` on standard-layout structs like `Context` and `Arguments`, we get the distance in bytes from the start of the object to the member, including any padding the compiler inserted for alignment. Look at the third check. `call` is 56 bytes into `Arguments`. Add the 80-byte offset of `args` in `Context` to get the 136 bytes we need in assembly. <RefLink :id="2" preview="In C++23, offsetof counts padding before the member in the byte offset." />

There are things these checks won’t catch. Swap the lines for `ra` and `sp`, for instance, and `args` farther down stays right where it was. All three assertions we just wrote will pass. So let’s check `sp` and the final `t6` separately in the terminal, using a little file outside the project:

```bash
cd ~/cppos-lab/mine
mkdir -p ~/cppos-lab/lab
```

```cpp
#include "kernel/device/rv64/trap.hpp"

static_assert(sizeof(uintptr_t) == 8);
static_assert(offsetof(Context, kernel_sp) == 0);
static_assert(offsetof(Context, sp) == 16);
static_assert(offsetof(Context, temp_high) + 3 * sizeof(uintptr_t) == 248);
```

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei \
    -mabi=lp64 -std=c++23 -ffreestanding -I. -fsyntax-only \
    ~/cppos-lab/lab/layout-04.cpp
```

We need only the basic headers that ship with Clang here. `-I.` adds the current directory to the header search path so the compiler can find `kernel` in our project. With `-fsyntax-only`, we stop as soon as the checks are done. You can also deliberately change `16` in the experiment file to `8` and compile again to see which comparison the compiler reports. Change it back to `16` afterward and get a clean compile before going on.

## Filling in the top of the user stack

Go back to `boot/kernel.cpp`. Find the line that includes `console.hpp` and add our new header above it. The two lines should now sit together like this:

```cpp
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
```

Keep the two existing external declarations. Farther down, find the inner pair of braces in `KernelMain`. We don’t need to change any of the code after that block that checks the page count and shuts down. Select everything from `Space space;` through `Print(" bytes ready\n");` and replace it with the following:

```cpp
        Context context{};
        context.pc = memory::kImageBegin;
        context.sp = memory::kUserTop;
        Space space;
        Require(space.create() && space.map(context.pc, Access::kExecute, kProbe, kProbeSize),
                "code");
        Require(space.map(context.sp - memory::kPageSize, Access::kWrite), "stack");
        Print("entry: ");
        Decimal(context.pc);
        Print(" stack: ");
        Decimal(context.sp);
        Print("\n");
```

Open `kernel/memory/page_config.h` and you’ll find the entry point `0x10000` and stack top `0x800000`. Hang on. Didn’t we just write `Space::walk` to reject any address greater than or equal to `kUserTop`? Why are we putting that very value in `sp` now?

Think back to the start of a function we looked at in Station 1. Right on entry, it subtracted the size of the stack frame from `sp` before storing anything in the space it had made. The stack grows toward lower addresses. On an empty stack, `sp` points one byte past the end, so nobody’s reading or writing `0x800000` yet.

Suppose our function needs 16 bytes. After the subtraction, `sp` lands at `0x7ffff0`. Count from there through `0x7fffff` and we have exactly the 16 bytes we need, all within the range we just mapped from `0x7ff000` to `0x7fffff`. Never mind the `kStackPages` in the configuration. We called `map` only once this time, so we supplied just one page.

::: warning
Don’t put `&context` in `context.sp`. That’s the address of an object on the kernel stack, and user mode doesn’t even have permission to access it. If you pass `0x800000` directly to `map`, you’re outside the permitted mapping range and the serial console will report `panic: stack`. It’s the starting address we pass to `map` that needs to come down by one page. The user’s initial stack top stays at the upper bound.
:::

```bash
cd ~/cppos-lab/mine
cmake --build build-04 --target run
```

We saw `entry: 65536 stack: 8388608`. Our `Decimal` prints in decimal, so you’re seeing the same entry point and stack top written a different way. So far we’ve just assigned values to members of an object. The processor’s `sp` is still pointing neatly at the kernel stack.

Look again at that `RunUser` line at the beginning. Under the RV64 LP64 calling convention we’re using here, we pass the context pointer in `a0` and the `satp` value in `a1`. Once the user program is running, `a0` belongs to it again. If we’re still counting on `a0` to find the context, what we read out is likely to be a `42`.

When `RunUser` returns, we’ll have to free up `a0` again. The `Trap` it returns is just two machine words, so the same convention lets us return it in `a0` and `a1`. The former holds the trap cause `cause` reported by the processor and the latter holds the additional information `value`. To read the user’s `42` in C++, look in `context.args.first`. <RefLink :id="3" preview="How integer arguments and aggregates of at most two machine words are passed and returned." />

We now have a function declaration and both arguments ready. Next time, [write the first half of RunUser](./04-satp.md) so the processor can start using the page tables we built.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="RISC-V ABIs: Register Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-register-convention.html" />
<ReferenceItem :id="2" author="cppreference" title="offsetof" url="https://en.cppreference.com/w/cpp/types/offsetof.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Procedure Calling Convention: Integer Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
</ReferenceCard>
