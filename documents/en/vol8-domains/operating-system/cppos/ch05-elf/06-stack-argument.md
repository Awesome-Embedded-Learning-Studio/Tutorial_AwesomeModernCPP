---
title: "Putting an Argument on the User Stack and Passing It in a0"
description: "We write a string to a user page, set the initial values of sp and a0, and try an oversized argument to see if the page pool recovers after a failed load."
chapter: 5
order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch05-elf/06-stack-argument.md
  source_hash: 2a2d180b78f6e9e429d18be20cbafecf5a645531230681c707f75cc7d5580213
  translated_at: '2026-12-29T06:07:48+00:00'
  engine: anthropic
  token_count: 1832
---

# Putting an Argument on the User Stack and Passing It in a0

[We've loaded the code and data](./05-map-segments.md). We're still missing the pointer to pass to `UserStart(const char* args)`. Could we just write `const char* args = "2"` in the kernel and put the value of `args` directly into `context.args.first`?

Look back at the mappings `Space::create` sets up for kernel code and read-only data. The page table entries do have the read flag `kRead`, but did we ever add `kUser`? The kernel can read the character `'2'` from its own read-only region. Give the user program the same address and it can't read even the first byte. We have to copy the characters to a page the user can read, then give `UserStart` the **user virtual address of the copy**.

## How Far Down from the Top of the Stack

Return to `mine` in the terminal and look at the configuration we left at Station 3. Jot down the values of `kUserTop`, `kStackPages`, and `kPageSize`.

```bash
cd ~/cppos-lab/mine
grep -E 'kUserTop|kStackPages|kPageSize|kStackAlignment' kernel/memory/page_config.h
grep kArgumentSize kernel/process/process_config.h
```

We'll allocate four pages for the user stack, each `0x1000` bytes long. Subtract one page from `0x800000` toward lower addresses to get the start of the first page, `0x7ff000`. Subtract twice more to reach `0x7fe000` and `0x7fd000`. The fourth page starts at `0x7fc000`. So the highest address we can actually use is `0x7fffff`. Writing even one byte at `0x800000` is already out of bounds.

Our `"2"` takes just two bytes including the terminator. Why not subtract 2 from `0x800000` and point `sp` there? Look at the result, `0x7ffffe`. The last hex digit is `e`. The calling convention we're using on RV64 requires the stack pointer to be aligned to 128 bits on function entry. That's 16 bytes, so the last digit has to be 0. <RefLink :id="1" preview="The stack grows toward lower addresses and the standard calling convention requires stack pointer alignment" />

We'll just reserve 128 **bytes** for arguments every time. Watch the units here. Our own `kArgumentSize` is eight times the alignment requirement. Subtract `0x80` from the top of the stack and we get `0x7fff80`. Now even if you pass an empty string, we don't have to work out the alignment on the fly.

Keep `map_segment` from last time and the closing brace after it. Reopen the anonymous namespace at the end of `kernel/process/load.cpp` and add `map_stack` to allocate pages for the stack.

```cpp
namespace {
bool map_stack(Space& space, Context& context, const char* args) {
    static_assert(process::kArgumentSize % memory::kStackAlignment == 0);
    static_assert(process::kArgumentSize <= memory::kStackPages * memory::kPageSize);
    size_t length = 0;
    while (length < process::kArgumentSize && args[length] != '\0') {
        ++length;
    }
    if (length == process::kArgumentSize) {
        return false;
    }
    for (size_t page = 1; page <= memory::kStackPages; ++page) {
        if (!space.map(memory::kUserTop - (page * memory::kPageSize), Access::kWrite)) {
            return false;
        }
    }
    context.sp         = memory::kUserTop - process::kArgumentSize;
    context.args.first = context.sp;
    return space.write(context.sp, args, length + 1);
}
}
```

Try a `length` of 127. If `args[127]` holds the terminator, we copy the preceding 127 bytes along with that zero. If it's still a character like `'2'`, `length` reaches 128 on the next iteration. Since the left side of the `while` condition is already false, we never read `args[128]`.

We wrote `length + 1` quite deliberately. If you copied just the characters, the zeros already in the fresh page could make the program work by accident. Even if we see 42 later, that won't prove the loader copied the terminator.

Compare the two addresses in `space.write`. The kernel supplies the source pointer `args`, and the caller must guarantee that we can read up to the terminator or the capacity limit. We won't be able to use pointers supplied by user programs that way. The destination `context.sp` belongs to the user program. We haven't had the processor switch page tables yet, so treating that number as a kernel pointer would write to the wrong place. We need `space.write` to walk the page table, find the physical page holding the stack, and then copy the bytes.

We're only passing one pointer, so why put the same number in two places? Find `user_registers ld` in `kernel/device/rv64/trap.S`. When `RunUser` gets here, it loads `context.sp` into the user's `x2` (`sp`) and `context.args.first` into `x10` (`a0`). We want `UserStart` to receive its first argument like an ordinary function, so `a0` has to point to the start of the string. Where we put the string on the stack is our own choice. <RefLink :id="2" preview="x2 is the stack pointer and x10 is the first integer argument register" />

Try the arithmetic for the first two instructions we'll see in the next article. On entry to `UserStart`, both `sp` and `a0` are `0x7fff80`. After `addi sp, sp, -0x10`, the stack pointer moves down to `0x7fff70`. Next `sd ra, 0x8(sp)` writes from `0x7fff78` through `0x7fff7f`, stopping just short of our string. Follow the unchanged `a0` and `0x7fff80` still holds the character `'2'`, with a zero right next door at `0x7fff81`. We pass just this string, so there's no program name or array of `argv` pointers on the stack.

## Who Owns the Pages If Stack Setup Fails

Suppose we've loaded the code and data before we discover in `map_stack` that the argument is too long. If we build the mappings directly in the caller's `space`, can returning `false` alone undo them? Shorten the argument and try again, and even the code page's address is already taken. We'll build the page table in a temporary `Space` and hand it over only once the stack is ready too. Finish the public function outside the anonymous namespace we just used:

```cpp
bool LoadUser(Space& space, Context& context, Image image, const char* args) {
    Executable plan{};
    Space      pending;
    if (!args || space.satp() != 0 || !ParseElf(image, plan) || !pending.create()) {
        return false;
    }
    for (size_t i = 0; i < plan.count; ++i) {
        if (!map_segment(pending, plan.segments[i])) {
            return false;
        }
    }
    Context initial{};
    initial.pc = plan.entry;
    if (!map_stack(pending, initial, args)) {
        return false;
    }
    space   = std::move(pending);
    context = initial;
    return true;
}
```

We use `space.satp()` to check for a root page table. An empty `Space` returns zero. This function just calculates the value we'll write to the register later. It doesn't read the processor's current `satp`, so we can call it in our Linux tests too. If the caller has already built a page table, we return at the first `if`.

Notice the two local variables. If we `return false` partway through, the `unique_ptr` that owns the page table in `pending` calls `ReleaseTree` to give back the pages we've acquired, one by one. Only when we reach `space = std::move(pending)` does the caller's `space` take over the page table. That's also when we hand the initial register values we prepared in `initial` to `context`. Notice that `initial.pc` takes `plan.entry` from the file header. Don't assume the first segment starts at the entry point.

::: warning Don't let the processor use this page table yet
We can safely reclaim every page on a failed load because the processor isn't using the page table in `pending` yet. Once you've handed a page table to the processor, you have to wait for the return assembly from the last station to disable address translation and flush the old translations before giving the pages back to our pool.
:::

## Passing 128 Characters, Then Just One

Create `../lab/elf/stack.cpp`. On the first attempt we'll deliberately leave out the terminator and check the caller's `pc` and the page pool. On the second we'll change only the argument and see if we can reuse the same `space` and `context`.

```cpp
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include "kernel/process/load.hpp"
#include "kernel/process/process_config.h"

int main() {
    std::ifstream file("build-05/kernel-programs/probe.elf", std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{file}, {});
    Image image{bytes.data(), bytes.size()};
    Space space;
    Context context{};
    context.pc = 99;
    const auto before = Pages::self().available();
    char full[process::kArgumentSize];
    for (auto& ch : full) ch = '2';
    assert(!LoadUser(space, context, image, full));
    assert(space.satp() == 0 && context.pc == 99);
    assert(Pages::self().available() == before);
    std::printf("rejected: pc=%zu free=%zu\n", size_t(context.pc), before);

    assert(LoadUser(space, context, image, "2"));
    char text[2]{};
    assert(space.read(text, context.args.first, sizeof(text)));
    std::printf("pc=%#zx sp=%#zx a0=%#zx bytes=%02x %02x\n",
                size_t(context.pc), size_t(context.sp), size_t(context.args.first),
                unsigned(text[0]), unsigned(text[1]));
}
```

This time we include `load.hpp`, so pass both implementation files to the compiler.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined ../lab/elf/stack.cpp \
    kernel/process/elf.cpp kernel/process/load.cpp kernel/memory/pages.cpp \
    kernel/memory/space.cpp test/poison.cpp -o ../lab/elf/stack
../lab/elf/stack
```

```text
rejected: pc=99 free=256
pc=0x10000 sp=0x7fff80 a0=0x7fff80 bytes=32 00
```

If you see `32`, don't rush to change the argument. We're displaying the last two bytes in hexadecimal, and the character `'2'` has the code `0x32`. If the assertion on the free page count fails, check whether you called `create()` on the caller's `space`. If the second load fails too, make sure you launched from `mine` and that the previous `probe.elf` still passes `ParseElf`.

Now let's add `load.cpp` to the top-level `CMakeLists.txt`. Replace the block we changed in the fourth article once more and leave everything else alone.

```cmake
set(PORTABLE_SOURCES
    kernel/memory/pages.cpp
    kernel/memory/space.cpp
    kernel/process/elf.cpp
    kernel/process/load.cpp)
```

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-05 -G Ninja
cmake --build build-05 --target kernel
```

Even if you start the kernel now, `KernelMain` still does what it did in the first article: it reports the size and shuts down. We've read the argument on Linux. Now let's [let the user program read it for itself](./07-exit.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Register Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-register-convention.html" />
</ReferenceCard>
