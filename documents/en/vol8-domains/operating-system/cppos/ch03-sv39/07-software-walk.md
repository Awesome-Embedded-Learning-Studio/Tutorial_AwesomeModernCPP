---
title: "Walking Page Tables in the Kernel with C++23"
description: "In the RV64 kernel, we give two mappings of 0x10000 different permissions, read a string back, destroy both trees, and find the actual page walk in the disassembly."
chapter: 3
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
  source: documents/vol8-domains/operating-system/cppos/ch03-sv39/07-software-walk.md
  source_hash: 77a8cd0a6f9174a242a5e795871e20332162c3f6ae7211bbe1466fe72893d924
  translated_at: '2026-12-29T06:15:33+00:00'
  engine: anthropic
  token_count: 2022
---

# Walking Page Tables in the Kernel with C++23

Try looking for `Space::satp()` in the kernel’s symbol table. We certainly wrote an implementation, and [we even used it in our Linux tests to compare two roots](./05-two-spaces.md). But when we let QEMU run the kernel to completion in a moment, the serial console will tell us the read-only page was protected, yet on our machine we couldn’t even find the function’s name.

If we never told the processor where the root table was, who stopped the write? Let’s go back to the `KernelMain` we left at the end of Station 2 and try giving the same write request to two different `Space` objects.

## Looking up 0x10000 in both trees

Go back to your own project in the terminal. Now that we’ve put `ReleasePage` and `OwnedPage` in `kernel/memory/space.cpp`, we can take their definitions out of the startup code. Replace all of `boot/kernel.cpp` with the following. Don’t keep the old unnamed namespace.

```bash
cd ~/cppos-lab/mine
```

```cpp
#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"

extern "C" void KernelMain() {
    {
        constexpr auto kAddress = memory::kImageBegin;
        constexpr char kMessage[] = "Sv39 ok";
        Space first;
        Space second;
        Require(first.create() && second.create(), "root tables");
        Require(first.map(kAddress, Access::kWrite) && second.map(kAddress, Access::kRead), "map");
        Require(first.write(kAddress, kMessage, sizeof(kMessage)), "write");
        char text[sizeof(kMessage)]{};
        Require(second.read(text, kAddress, 1) && text[0] == 0, "shared frame");
        Require(!second.write(kAddress, kMessage, sizeof(kMessage)), "read-only mapping");
        Require(first.string(text, kAddress, sizeof(text)), "read");
        Print(text);
        Print(": private frames, read-only page protected\n");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Print("page tables released\n");
    Shutdown();
}
```

Don’t bring over the addresses we used in `test_ranges()` on Linux. We’re borrowing fresh pages here and using `kImageBegin` (`0x10000`). `first` gives it a readable, writable page, while `second` gives it a read-only page. Remember [our opening example with the two arrays](./01-page-number.md)? Both walks use root entry 0, middle entry 0, and bottom-level entry 16. Those two entries have identical indices but live in different tables. Even the root tables are on different pages.

We have `first` write `Sv39 ok`, 8 bytes including the terminating zero. If the two sides used the same data page, you’d get `S` when reading the first byte through `second`. In `Require` we check both that we can read the byte and that it’s zero. Then we deliberately try writing the same contents to the read-only page. We expect `second.write` to return `false`, hence the `!` in front of it.

Why don’t we pass `kMessage` to `Print`? If we printed the original string directly, you’d see `Sv39 ok` on the serial console even if we got the page walk wrong. Trace `text` back and you’ll find the last thing that wrote to it was `first.string`. To see `page tables released` afterward, we have to wait until [both `Space` objects have been destroyed](./06-release.md) and the pool has all 256 pages again.

## Tracking down a problem with the first line

Keep using [the `build-03` we configured for the Linux tests](./05-two-spaces.md).

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-03 -G Ninja
cmake --build build-03 --target run
```

We built the C++23 kernel on Arch Linux with Clang and LLD 23.1.7 and ran it with QEMU 11.2.0. Notice the two extra lines after the OpenSBI 1.8.1 messages:

```text
Sv39 ok: private frames, read-only page protected
page tables released
```

If you see `panic: shared frame`, can you be sure both address spaces share a data page? There’s also an `&&` in the original `Require`. Temporarily replace the line containing `"shared frame"` with two lines and rerun the same `run` target.

```cpp
Require(second.read(text, kAddress, 1), "second read");
Require(text[0] == 0, "shared frame");
```

If you get `second read`, check whether `permissions(Access::kRead)` includes both `kUser` and `kRead`. If you still get `shared frame`, we could read the byte but it wasn’t zero. Now check the pages from the two calls to `map` and see whether the zeroing code is still in `take()`. Restore the original code when you’re done.

If you saw the first line but stopped at `leaked tree`, how about finding out how many pages are left in the pool? Temporarily add two lines just before the last `Require`:

```cpp
Decimal(Pages::self().available());
Print("\n");
```

Run `run` again. If there are exactly 246 pages left, work out `256 - 246`. Each tree needs two pages for the root and kernel middle tables, plus three more for the two user tables and a data page. The ten missing pages are exactly enough for both trees. Check whether you put the page count check inside the inner braces. Once you’ve fixed it, remember to remove the temporary printout.

## Teaching the automated tests about the new output

Open `test/boot.cmake`. Keep the first line and everything from `math(EXPR limit ...)` onward and change only the expected output in `set(expected ...)`.

```cmake
set(expected
    "Sv39 ok: private frames, read-only page protected"
    "page tables released")
```

```bash
cd ~/cppos-lab/mine
cmake --build build-03 --target check
tail -n 2 build-03/kernel.elf.serial.log build-03/kernel_ubsan.elf.serial.log
```

When we run `check`, every time the script finds one message it looks for the next one only in the remaining output, so getting them in reverse order won’t pass either. The script also checks for `panic:` and looks at how the emulator exited. Here are a few lines from our CTest log this time:

```text
    Start 1: host.pages
1/4 Test #1: host.pages .......................   Passed    0.01 sec
    Start 2: host.space
2/4 Test #2: host.space .......................   Passed    0.01 sec
    Start 3: rv64.kernel
3/4 Test #3: rv64.kernel ......................   Passed    0.13 sec
    Start 4: rv64.kernel_ubsan
4/4 Test #4: rv64.kernel_ubsan ................   Passed    0.12 sec

100% tests passed out of 4
```

The wording at the end may vary slightly with your tool versions. When we repeated the test with Clang 20.1.2, we saw `100% tests passed, 0 tests failed out of 4`. We’ll also check the ends of both serial logs. The plain kernel and the checked kernel should both print the same two lines we just saw.

If you have only three tests and `host.space` is missing, go back to [where we added `space` to the test loop](./05-two-spaces.md). If just the two kernel tests complain that they can’t find `reused frame: zeroed`, the boot script is still waiting for the output from the last station. Check that you edited `test/boot.cmake` in your own project.

## Finding the write permission check

Now run the following two commands in `mine`. `llvm-nm` shows us the symbols, while `llvm-objdump` translates the kernel’s machine instructions into assembly. <RefLink :id="1" preview="Options in llvm-objdump for disassembly and displaying C++ symbols." />

```bash
llvm-nm -nC build-03/kernel.elf
llvm-objdump -dC build-03/kernel.elf | less
```

We found the following lines in the symbol table, but no separate `Space::satp()` and no sign of the name `Space::check` either. That’s odd. We definitely called `check` right at the start of `write`. Did we skip even the permission check?

```text
00000000802002ba T Space::walk(unsigned long, bool) const
0000000080200410 T Space::map(unsigned long, Access, void const*, unsigned long)
00000000802004f0 T Space::read(void*, unsigned long, unsigned long) const
00000000802005fa T Space::write(unsigned long, void const*, unsigned long) const
0000000080200706 T Space::string(char*, unsigned long, unsigned long) const
```

In `less`, type `/Space::write` and press Enter, then look down for the first call to `Space::walk`. Here’s an excerpt from the instructions Clang 23.1.7 generated with `-O2`. Other versions may use different instruction addresses and registers.

```text
8020066e: c50080e7      jalr    -0x3b0(ra) <Space::walk(unsigned long, bool) const>
80200672: d571          beqz    a0, 0x8020063e <Space::write(unsigned long, void const*, unsigned long) const+0x44>
80200674: 6108          ld      a0, 0x0(a0)
80200676: 895d          andi    a0, a0, 0x17
80200678: fd6512e3      bne     a0, s6, 0x8020063c <Space::write(unsigned long, void const*, unsigned long) const+0x42>
```

The pointer `walk` returns is in `a0`. Look at the target of `beqz`. If the value in `a0` is already zero, we go straight to the instructions that restore the registers and exit the function. Only if we got the address of an entry will `ld` read its contents back into `a0`. The same register now holds a different value. Don’t treat it as a pointer anymore. <RefLink :id="3" preview="Argument and return value registers in the RISC-V integer calling convention." />

Scroll up a few lines and you’ll find `li s6, 0x17`. That’s exactly [the permission mask we worked out when we wrote `check`](./04-copy.md). The `andi` does `*entry & 0x17`. A read-only page lacks `0x04`, leaving `0x13` in `a0`. Follow `bne` back to its target address, `0x8020063c`. There you’ll find `li a0, 0x0`. Since `0x13` doesn’t equal the `0x17` in `s6`, we branch here to set the return value to zero. That’s the `false` returned by `second.write`. So this build put the check right inside `write`.

What about `first`, which allows writes? Once we’ve checked the whole range, you’ll see another `walk` at `0x8020069c`. Look farther down. `srli` shifts right by `0xa` bits, `slli` shifts left by `0xc` bits, and only then do we call `Pages::resolve`. There are both shifts we wrote in `frame`, dropping 10 bits and putting 12 back.

::: warning Returning false is different from the processor raising a page fault
Press `g` in `less` to go back to the beginning, then type `/satp` and look for an instruction that writes the register. Press `q` to quit when you’re done. We didn’t find any such instruction in the kernel disassembly. Our startup code didn’t give either tree to the processor.

What we just did was call C++ functions in supervisor mode, treating `0x10000` as an integer for calculating indices. The read-only page lacked the required permission, so `write` returned `false`. No user program ever executed an instruction to store data at `0x10000`. Only when we write the Sv39 mode and root page number into `satp` will the processor translate user addresses through the selected page table. At that point, if you write one byte to a read-only page in user mode, the processor will raise a store page fault, and we’ll have to handle that exception in the kernel. <RefLink :id="2" preview="The mode and root page number in satp, the supervisor address translation and protection register." />
:::

There’s already one problem if we want the processor itself to fetch instructions from `0x10000`. We gave `first` a readable, writable page and `second` a read-only page. We don’t have a single executable user page. [At the next station we’ll put two instructions in an executable page](../ch04-user-trap/index.md), give the processor the root page number, and see how a user program brings 42 back into the kernel.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="LLVM" title="llvm-objdump · LLVM’s object file dumper" url="https://llvm.org/docs/CommandGuide/llvm-objdump.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA · Supervisor Address Translation and Protection Register" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="Procedure Calling Convention · Integer Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
</ReferenceCard>
