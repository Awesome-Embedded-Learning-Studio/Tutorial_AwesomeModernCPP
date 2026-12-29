---
title: "Why We Still Need alignas for a 4096-Byte Object"
description: "We define Page in our own kernel, use C++23’s sizeof and alignof to distinguish page size from the alignment of its starting address, then check two adjacent pages."
chapter: 2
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
  source: documents/vol8-domains/operating-system/cppos/ch02-frames/02-page.md
  source_hash: 6a167b1584651fbda8116ca892ba0acc581ffe5d4e782898b02effc273b3c5cc
  translated_at: '2026-12-29T06:04:15+00:00'
  engine: anthropic
  token_count: 1652
---

# Why We Still Need alignas for a 4096-Byte Object

[Last time, we put 512 numbers in a `std::array`](./01-headers.md). The whole array takes up exactly 4096 bytes. If we put it at address `0x80400008`, can we use it as a page?

Work out where the last byte of that array lands. The first byte is at offset 0, so the last is at offset 4095. Add that to the starting address and we get `0x80401007`. That’s a problem: the 8 bytes starting at `0x80401000` are already on the next page.

## How we’ll allocate memory

In Station 1, we set aside 64 KiB for the kernel stack. The stack is a fine place for integers a function needs temporarily. But at the next station we’ll build a table that the processor will keep coming back to when it looks up addresses. If we define an ordinary local array in the function that builds the table, the array’s lifetime ends when we return from that function. What happens the next time the processor looks up an address? We need to find another block of memory and hang on to it until the processor no longer needs the table.

We’ll have the kernel set aside a region of memory and lend it out in chunks of exactly 4096 bytes. We call a block of physical memory aligned on a page boundary like this a **page frame**. That’s what we mean when we talk about borrowing a page. We’re using QEMU to emulate both the RISC-V processor and the physical memory it can access. When you run a little program on Linux in a moment, though, you’ll see addresses in a Linux process. We’ll use those to check how C++ objects are laid out.

Why 4096 in particular? At the next station, we’ll use RISC-V’s Sv39, a way for the processor to translate addresses by looking them up in a table. Pick any byte in a page. Its position within that page is encoded in the low 12 bits of its address. We call that number the page offset. With 12 bits we can represent numbers from 0 through 4095, just enough to number each of the 4096 bytes in a page. <RefLink :id="1" preview="The 12-bit page offset, base page size, and page table alignment requirements in Sv39." />

It’s easy to spot the boundaries if you write addresses in hexadecimal. A page starts only where the last three digits are `000`. At `fff`, we’re at the last byte of the page. What happens if we add 1? The offset starts over at 0 and it’s the page number in front of it that changes. With base pages of this size, we can calculate the starting address from the page number, and we know exactly how long each page is.

Now look at `0x80400008` again. That `008` at the end tells us we’ve skipped the first 8 bytes of the page. If we put a page table here and give the processor just the number of the page it’s on, it’ll look for the start of the table at `0x80400000`. If we’re already 8 bytes off on the very first number, how are we going to look up anything else?

## Reusing the 4096 we wrote in Station 1

Go back to the project you’ve been writing by hand and open the header that supplied addresses to our linker script. This is where we start making changes in `mine`.

```bash
cd ~/cppos-lab/mine
```

Press `Ctrl+W` and search for `kPageSize` to find our original constant. We can leave it as is.

```cpp
CPPOS_LAYOUT(size_t, kPageSize, 4096);
```

Now look farther down for `#undef CPPOS_LAYOUT`. There are already two `static_assert` declarations inside the `#ifdef __cplusplus` that follows it. Add two lines **before** them. Here’s the whole end of the file so you don’t accidentally put the new constants outside the closing brace of `memory`.

```cpp
#undef CPPOS_LAYOUT

#ifdef __cplusplus
inline constexpr size_t kPageCount      = 256;
inline constexpr size_t kEntriesPerPage = kPageSize / sizeof(uint64_t);

static_assert(kKernelText % kKernelRegion == 0);
static_assert(kKernelStack % kStackAlignment == 0);
}
#endif
```

We use `uint64_t` to spell out the width of each number. Each takes up 8 bytes, so dividing `kPageSize` by 8 gives us 512 for `kEntriesPerPage`. The other number, `kPageCount`, is our own choice. We’ll reserve just 256 pages for later use. The page contents alone take up `256 × 4096 = 1048576` bytes, or 1 MiB.

If you borrow all 256 pages, is the kernel code still there? Of course it is, and so is the 64 KiB stack we just mentioned. When you see a free page count of 0 later on, all we’ve exhausted is the memory the kernel set aside specifically for us to borrow. Even if you give QEMU more memory, the `kPageCount` we wrote here won’t change with it.

Remember preprocessing the linker script in Station 1? The linker also reads the expanded contents of this header. By putting the constants inside `#ifdef __cplusplus`, we keep C++ expressions such as `sizeof(uint64_t)` out of the linker’s sight. Put them outside the conditional and the linker won’t know what to make of them.

Once you’ve saved and closed the file, create a new header in the same directory, `kernel/memory/pages.hpp`.

We put `alignas` on the type itself. That way, when you define an array of `Page` objects somewhere else, you won’t have to remember to specify the alignment again on the array. <RefLink :id="2" preview="What alignas on a class definition means in C++23." />

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <array>

#include "kernel/memory/page_config.h"

struct alignas(memory::kPageSize) Page {
    std::array<uint64_t, memory::kEntriesPerPage> words;
};
static_assert(sizeof(Page) == memory::kPageSize);
```

Notice that the last line still checks `sizeof`. If we already have `alignas`, why check the size too? Suppose we’d like to add a `bool` after `words` to keep track of whether the page is on loan. The array already has all 4096 bytes to itself. Where would the `bool` go? And the next `Page` still has to start on an aligned boundary. In a moment we’ll actually add one and see.

## Two measurements on the same array

Go back to the project root. We’re about to write a little Linux program with a `main`, so it still belongs outside the project in `lab`. The kernel’s entry point is still our original `KernelMain`.

```bash
cd ~/cppos-lab/mine
```

We’ve also defined a `Plain` here with exactly the same members as `Page`, just without the `alignas`. We use `alignof` to ask the compiler what number the starting address of an object of this type must be a multiple of. <RefLink :id="3" preview="alignof returns a type’s alignment requirement in bytes." />

```cpp
#include "kernel/memory/pages.hpp"
#include <cstdio>

struct Plain { std::array<uint64_t, memory::kEntriesPerPage> words; };
Page pair_of_pages[2];

int main() {
    std::printf("plain: %zu %zu\n", sizeof(Plain), alignof(Plain));
    std::printf("page: %zu %zu\n", sizeof(Page), alignof(Page));
    for (auto& page : pair_of_pages) {
        auto address = reinterpret_cast<uintptr_t>(&page);
        std::printf("remainder: %zu\n", static_cast<size_t>(address % memory::kPageSize));
    }
}
```

Notice the reference sign `&` after `auto`. We want the address of each element in the array itself. If you write `auto page`, you’ll measure the address of a copy in the loop. We convert the pointer to `uintptr_t`, an unsigned integer type that can hold an address here, and take the remainder after dividing by the page size. `%zu` is the `printf` format for `size_t`.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/layout.cpp -o ../lab/layout
../lab/layout
```

`-I.` tells the compiler to look for `kernel` in our current directory, `mine`. We ran this with Clang 23.1.7 natively on Linux. Compare the first two lines: object size is on the left, alignment on the right.

```text
plain: 4096 8
page: 4096 4096
remainder: 0
remainder: 0
```

Divide our original `0x80400008` by 8 and the remainder is exactly 0. That satisfies the alignment requirement for `Plain` here. But look at the second line: it won’t do for `Page`. The two zeros below are the remainders we measured for the starting addresses of the two pages this time. Even if you happen to get two zeros for `Plain` on one run, you can’t treat the 8 on the first line as 4096.

::: warning Don’t record whether a page is in use at the end of the page itself
Try this only in `../lab/layout.cpp`. On a new line below `struct Plain`, write `struct Extra { Page page; bool used; };` and on the next line write `static_assert(sizeof(Extra) == sizeof(Page));`. Compile again with the same command and you’ll see the compiler complain that the sizes don’t match. When you’re done, remove the two lines you added and wait for a successful compile before running the program. The old executable might still be there after a failed compile. Run it directly and you’ll just see the old numbers again.
:::

On our machine, Clang listed both sizes in the diagnostic.

```text
<stdin>:3:29: note: expression evaluates to '8192 == 4096'
```

We fed the test code to the compiler on standard input, hence the `<stdin>` at the start. You’ll see your own filename. All we added was one `bool`, yet to keep the next object aligned, each `Extra` ended up taking two whole pages! [Next time, we’ll put the flags in a small array alongside the page array](./03-pool.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: Sv39" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html#sv39" />
  <ReferenceItem :id="2" author="cppreference" title="alignas specifier" url="https://en.cppreference.com/w/cpp/language/alignas.html" />
  <ReferenceItem :id="3" author="cppreference" title="alignof operator" url="https://en.cppreference.com/w/cpp/language/alignof.html" />
</ReferenceCard>
