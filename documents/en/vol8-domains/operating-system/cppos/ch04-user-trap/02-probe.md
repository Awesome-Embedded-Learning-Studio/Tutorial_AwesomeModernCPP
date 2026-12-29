---
title: "Our First User Program Is Just Two Instructions Long"
description: "We assemble li and ecall into eight bytes, put them in a read-only, executable user page in the kernel, then read them back to check them."
chapter: 4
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
  source: documents/vol8-domains/operating-system/cppos/ch04-user-trap/02-probe.md
  source_hash: fe08369968dbed55a65de0468a7883ee1cd1aaef96f352022186f0f04fc2c942
  translated_at: '2026-12-29T06:17:25+00:00'
  engine: anthropic
  token_count: 1466
---

# Our First User Program Is Just Two Instructions Long

[Last time](./01-privilege.md) we agreed to have the user program execute an `ecall`. With just that one instruction in the whole program, the kernel would know it had been there, but how would we know what it had worked out?

We’d like to get a number back too. In Station 1, [we followed the RV64 addition instructions to add 19 and 23](../ch01-boot/02-cross-compile.md). The register that held the return value was `a0`. We’ll borrow it again and add an instruction to set `a0` before the `ecall`. Using `a0` here is our own arrangement with the user program. The processor doesn’t require `ecall` to hand over an integer. <RefLink :id="1" preview="An environment call raises an exception corresponding to the current privilege level." />

## Asking the assembler how long the program is

Create an assembly file in the terminal. Make sure the final `S` is uppercase.

```bash
cd ~/cppos-lab/mine
```

```asm
.section .rodata.probe,"a"
.balign 4
.global kProbe
kProbe:
    li a0, 42
    ecall
probe_end:
.balign 8
.global kProbeSize
kProbeSize:
    .quad probe_end - kProbe
```

You may already have noticed something. These are instructions, so why put them in `.rodata` alongside the kernel’s strings? Because all we need to do in the kernel is copy some data. Once we know its starting address and length, we can ask `Space::map` to move it into another page. It’s when the processor fetches instructions from that page that the user’s execute permission comes into play.

We call the location of the first byte `kProbe` and the location just past the last byte `probe_end`. Subtract one address from the other and we have the length. Notice where `.balign 8` goes. To make it easy for RV64 to read an eight-byte number, we start the following `kProbeSize` at an address that’s a multiple of eight. If we put `probe_end` after the alignment directive and the assembler inserted a few bytes of padding, our program would suddenly look longer than it really is.

We haven’t defined `kProbeSize` as a symbol whose value is the length itself. We’ve set aside storage for it and used `.quad` to write an eight-byte integer there. When we read this number by name from C++ in a moment, we need some memory to read it from. <RefLink :id="2" preview="How to use the assembly directives .balign, .global, .quad, and .section." />

We can compile `probe.S` on its own without changing the build configuration. Keep typing in the same terminal. We’ve excerpted just the contents of `.rodata.probe`:

```bash
mkdir -p ~/cppos-lab/lab
clang --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei \
    -mabi=lp64 -mno-relax -c kernel/device/rv64/probe.S \
    -o ~/cppos-lab/lab/probe-04.o
llvm-objdump -s -j .rodata.probe ~/cppos-lab/lab/probe-04.o
```

```text
Contents of section .rodata.probe:
 0000 1305a002 73000000 08000000 00000000  ....s...........
```

Skip the `0000` that gives the offset and read the remaining hexadecimal digits two at a time, one byte per pair. The initial `13 05 a0 02` corresponds to `li a0, 42`, followed immediately by `73 00 00 00` for `ecall`. Why are there another eight bytes after that? The RV64 machine we’re emulating is little-endian. The low byte of an integer goes at the low address, so `08` followed by seven zeros gives us the length we just calculated, `8`.

The `li` we wrote is called a pseudoinstruction. It tells the assembler only that we want to load a constant into a register. Which instructions it uses to do that depends on the constant you supply. Change `42` to another number and the result might not take four bytes anymore. Our compiler options also allow two-byte compressed instructions. We’d rather add an extra label than leave C++ guessing how long the program is. If you try other constants, switch back to `42` afterward.

## Writing code to a user page without write permission

Open `cmake/rv64.cmake` and find `kernel/device/rv64/cpu.S` in `cppos_image`. Add `kernel/device/rv64/probe.S` on the line right below it and leave the closing parenthesis farther down alone. We haven’t written the trap entry point yet, so for now we’ll add only `probe.S`.

You can keep a copy of the original with `cp boot/kernel.cpp ~/cppos-lab/lab/kernel-03.cpp`. Then open `boot/kernel.cpp` and replace the string test with two trees from the last station with the little experiment below. Here’s the entire file:

```cpp
#include <stddef.h>
#include <stdint.h>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"

extern "C" const unsigned char kProbe[];
extern "C" const size_t kProbeSize;

extern "C" void KernelMain() {
    {
        Space space;
        constexpr auto kEntry = memory::kImageBegin;
        Require(space.create() && space.map(kEntry, Access::kExecute, kProbe, kProbeSize),
                "code");
        unsigned char copy[8]{};
        Require(kProbeSize == sizeof(copy), "probe length");
        Require(space.read(copy, kEntry, sizeof(copy)), "read code");
        for (size_t i = 0; i < sizeof(copy); ++i) {
            Require(copy[i] == kProbe[i], "probe bytes");
        }
        Require(!space.write(kEntry, copy, 1), "writable code");
        Decimal(kProbeSize);
        Print(" bytes ready\n");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Shutdown();
}
```

Look at the `extern "C"` declarations at the top. We treat `kProbe` as an array and read the number stored in `kProbeSize` as a `size_t`. Since we didn’t give the array declaration an element count, we can’t use `sizeof(kProbe)` to work out its size here. The temporary `copy` array we use for comparison, on the other hand, has a known size. We deliberately made this little experiment accept only the eight bytes we just saw. Once we load programs for real, we won’t need this array.

Look back at the `Space::map` we wrote at the last station. We get a physical page from the pool and write the instructions into it with `CopyBytes` before filling in the page number and permissions in the user page table. In `permissions`, `Access::kExecute` gives us a readable, executable user page. There’s no write permission at all.

When we call `space.write` with the user virtual address afterward, it has to check write permission in the entry. Notice that we’ve deliberately asked it to write back the very same first byte. Even if the write wouldn’t change a single bit, what does the permission check care about the value you’re writing? That’s why we use `!` in `Require` to expect a failure.

Let’s build and run in the terminal. If you’re continuing from the previous article, CMake will reuse the configuration in `build-04`. In case you’ve opened a new terminal, we’ve included the paths you need below too.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-04 -G Ninja
cmake --build build-04 --target run
```

We should see `8 bytes ready` this time. If the linker can’t find `kProbeSize`, use `llvm-nm ~/cppos-lab/lab/probe-04.o` and check for `Size` with a capital S, then go back to CMake and make sure you added `probe.S`. If the serial console prints `panic: code`, we’re already past linking. Check whether the root table was created, whether the address we passed to `map` was page-aligned, and whether we passed the length itself or its address.

::: warning
We’ll use just `run` this time. The boot test from Station 3 is still looking for `Sv39 ok`. If you use `check` now, of course it won’t find the old message. Don’t change the expected output to `8 bytes ready`. We haven’t even fetched a single user instruction yet. We’ll change the test once the user program can run and return to us.
:::

Neither of our two instructions touches the stack. Do we need to set up a separate stack for the user program, then? Let’s turn that around. Suppose we let the user program keep the kernel’s `sp`. Once it changes `sp`, where will we find the original kernel stack? Next time we’ll [find a place for each of the two stack pointers](./03-context.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
<ReferenceItem :id="2" author="GNU Binutils" title="Using as: Assembler Directives" url="https://sourceware.org/binutils/docs/as/Pseudo-Ops.html" />
</ReferenceCard>
