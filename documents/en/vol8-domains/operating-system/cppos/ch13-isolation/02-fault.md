---
title: "Trying fault on Address Zero, Kernel Memory, and a Code Page"
description: "We add the existing permission self-test to cppos in QEMU and compare the RV64 instructions with the page tables to see when a page is missing and when it's there but off-limits for a read or write."
chapter: 13
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch13-isolation/02-fault.md
  source_hash: 8c5c86281013301e6b5264a374d92f5a4d70313f289086fec12bfc5ac51e1aa2
  translated_at: '2026-12-29T06:19:43+00:00'
  engine: anthropic
  token_count: 1919
---

# Trying fault on Address Zero, Kernel Memory, and a Code Page

Last time, we had a parent and child each write a number at `0x11000`. The parent's 73 and the child's 37 left each other alone. Look again at those two `LOAD` lines from `llvm-readelf`. One page earlier, at `0x10000`, we have the user program's own code. If the processor can fetch the instructions we wrote from there, could we write a byte there while we're at it?

If you remember the permissions we picked for the code segment when we loaded programs at Station 5, you already know we can't write there. But there's one more thing I'd like to know. Who's going to stop us? We did check the page table for write permission in `Space::write`, but if a user program executes a memory store instruction itself, when would it ever call our C++ function?

Let's try it in QEMU. I wrote a little user program called `fault` specifically to test permissions in cppos. Have it try an access it shouldn't be allowed to make, and let's see what the kernel from Station 12 has to say.

## One Place Where We Need Two Assembly Instructions

If you're still looking at `cppos>`, type `exit` to get back to your shell prompt. We'll be editing an RV64 assembly file in your own project, then using the C++23 user program entry point we wrote earlier.

```bash
cd ~/cppos-lab/mine
```

The first address I'd like to try is zero. You might be thinking, can't we just make a null pointer in C++ and dereference it to read a value? What we want to observe is whether the page table stops an RV64 processor when it executes a load instruction. But dereferencing a null pointer to read a value is already undefined behavior in C++23. The compiler is under no obligation to leave us any particular load instruction. Making the pointed-to type `volatile` won't turn an invalid access into a valid C++ operation either. <RefLink :id="1" preview="Undefined behavior in C++, with an example of dereferencing a null pointer." />

So all we'll ask C++ to do is pass in an integer. Find the declaration of `EnableInterrupt` inside `namespace rv64`. Before you get to `namespace detail` below it, declare the two functions we're going to call:

```cpp
extern "C" void ProbeLoad(uintptr_t address);
extern "C" void ProbeStore(uintptr_t address);
```

Next, open `cpu.S` in the same directory and add the following two blocks after the `ret` at the end of `WaitForInterrupt`. Keep the original `ret`. We don't want the function that waits for an interrupt to fall straight through into `ProbeLoad`.

```asm
.section .text.ProbeLoad,"ax"
.global ProbeLoad
ProbeLoad:
    ld zero, 0(a0)
    ret

.section .text.ProbeStore,"ax"
.global ProbeStore
ProbeStore:
    sb zero, 0(a0)
    ret
```

Look at `0(a0)`. The `a0` in parentheses holds the first argument we passed in, and the zero in front is the offset. Where we read depends on what the caller put in `a0`. Pass in `0x80200000` and `ld` will try to read `0x80200000`. A zero offset doesn't send it off to read address zero.

On RV64, `ld` reads eight bytes at a time, but we've picked `zero` as the destination register. That's another name for `x0`, which won't keep anything you write to it. If we're throwing the result away, can the processor just pretend the load never happened? The RISC-V description of load instructions makes a special point of mentioning `x0`: exceptions and all other side effects must still occur. That suits us nicely. We want to see the exception and couldn't care less about the number we read. <RefLink :id="2" preview="RISC-V requires loads to raise exceptions as usual even when the destination is x0." />

The `sb` below it goes the other way. Reading `zero` always gives us zero, and `sb` writes just the low byte to the address in `a0`. So when we wrote `zero` in `ld`, we were discarding the value we read. In `sb`, that same `zero` specifies the value we want to write to memory.

You might be wondering why I had you put assembly for a user program in the `kernel` directory. Take a look at `cmake/rv64.cmake`. The `${kernel}_runtime` we build for user programs includes `kernel/device/rv64/cpu.S` too. What we call in `fault.elf` is user code linked into the program itself. The processor is still in user mode when it executes these instructions. Putting a source file in the `kernel` directory doesn't buy us permission to read the kernel.

## Who Gets the Argument We Type

Create `user/diagnostics/fault.cpp`. All the addresses we'll use come from the layout we settled on when we built the page tables, so you don't have to type those long hexadecimal numbers into the user program again.

```cpp
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/memory/page_config.h"
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    if (*args == 'k') {
        rv64::ProbeLoad(memory::kKernelText);
    } else if (*args == 't') {
        rv64::ProbeStore(memory::kImageBegin);
    } else {
        rv64::ProbeLoad(0);
    }
    Print("fault: unexpected access\n");
    return 1;
}
```

When we wrote the shell last time, we separated the command name from its arguments. Type `fault kernel` and the only name the shell looks up in the directory is `fault`. What `Main` gets is the string starting with `k`. This test program compares only the first letter. It never even looks at the `ernel` that follows. Pass no arguments and `*args` reads the zero that terminates the empty string, so we take the final `else`. Any first letter other than a lowercase `k` or `t` takes us there too. So if you want to try writing to the code page, watch that lowercase `t` at the start of `text`. Capitalize it and you'll be back to reading address zero.

Notice the `Print` at the end of `Main`. If the permissions are right, we should never see `fault: unexpected access`. The only way you'd get to read that line is if the memory access actually succeeded and the `ret` that follows took us back to `Main`. The `return 1` after that tells the shell the self-test failed. Don't mistake it for a fault code from the processor.

## Predicting Where We'll Stop from the Page Tables

Let's start at address zero. Look at the top of `Space::walk`. The lowest usable user address is one page size up from zero. We never mapped the first page when we built the page tables. By the time the user program executes `ld`, the processor is doing the lookup. It won't call our `Space::walk` again. With no valid mapping in the table, the processor can't read the data.

Look up `kKernelText` in `kernel/memory/page_config.h`. The `0x80200000` defined there is what `fault kernel` wants to read. If that address were unmapped too, how could the processor execute the instructions at the exception entry point back at Station 4, when it was still using the user process's page table on the way back from user mode? Turn to `Space::create`. There's an entry for the kernel code in `supervisor` all right, with read and execute permissions to boot. But we didn't give it `kUser`, so user mode still can't read it. <RefLink :id="3" preview="Sv39 address translation checks whether an entry is valid and whether the U, R, W, and X bits allow the current operation." />

What about `kImageBegin`, where `fault text` wants to write? You'll find its value, `0x10000`, in the same header. This time it really is the user's own code page. But in `map_segment` we picked `Access::kExecute` for executable segments. When `permissions` turns that into page table flags, we get `kUser` and `kExecute` plus the read permission that comes with `kLeaf`, but no `kWrite`. So we can fetch instructions from here without being able to change a single byte.

## Looking Back at the Compiled Program

Open `cmake/rv64.cmake` and add `user/diagnostics/fault.cpp` after the `user/diagnostics/check.cpp` we added last time. That's one line inside the `foreach` for user programs. Don't put it in the list of kernel sources. Save the file, then go back to the terminal and build:

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target kernel
llvm-readelf -lW build-13/kernel-programs/fault.elf
llvm-objdump -d build-13/kernel-programs/fault.elf | grep -A1 -E '(ld|sb)[[:space:]]+zero,'
```

Here are the `LOAD` entry I got this time and the two instructions to look for in the disassembly. With LLVM 20, you may see different notation for the offsets and different instruction addresses on the left.

```text
LOAD  0x001000 0x0000000000010000 0x0000000000010000 0x0000f2 0x0000f2 R E 0x1000
1007e: 00053003    ld zero, 0x0(a0)
10082: 8082        ret
10084: 00050023    sb zero, 0x0(a0)
10088: 8082        ret
```

Keep `0x10084` and `0x10000` straight. The first is where the `sb` instruction landed in my build. The second is where it tries to write when we run `fault text`. They happen to be on the same page, but it's the second address we'll print in the next article. Don't worry if you can't find the function name `ProbeStore` in the disassembly. The build script passes `-s` when linking user programs, so we'll just look at the instructions themselves.

::: warning
Now make sure you're trying this in the copy of cppos you started with `cmake --build build-13 --target run`. The kernel from Station 12 shuts down on an unexpected user exception, and any files held temporarily in memory will disappear when this run ends. If you want to keep some text around for comparison, wait until we change the exit code in the fourth article before writing it.
:::

```bash
cmake --build build-13 --target run
```

Once `cppos>` appears, type `fault` just once. Here's what I got:

```text
cppos> fault
panic: unexpected user trap
```

We're back in the terminal before we've even had a chance to type a second command. If you see `unknown command or spawn failed`, use `ls` to see if the `fault` we just added is in the directory, then check the list of user programs again. If the linker couldn't find `ProbeLoad` in the first place, check `.global` in `cpu.S`, the capitalization of the labels, and `extern "C"` in the header. Then rebuild `kernel` after making the corrections.

But just what was so unexpected about that `unexpected user trap`? We don't even know whether it was a read or a write that failed. Keep the program we just wrote. In the next article, we'll [print the cause and address the processor gave the kernel](./03-report.md), then try the two commands that take arguments.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="Undefined behavior" url="https://en.cppreference.com/w/cpp/language/ub.html" />
<ReferenceItem :id="2" author="RISC-V International" title="RV32I Base Integer Instruction Set: Load and Store Instructions" url="https://docs.riscv.org/reference/isa/v20250508/unpriv/rv32.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Supervisor-Level ISA: Virtual Address Translation Process" url="https://docs.riscv.org/reference/isa/v20250508/priv/supervisor.html" />
</ReferenceCard>
