---
title: "From Virtual to Physical Addresses: Working Out an Sv39 Page Number by Hand"
description: "We calculate the three levels of indices for 0x10000 and two addresses on either side of a 2 MiB boundary, then check our page table indices with C++23."
chapter: 3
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
  source: documents/vol8-domains/operating-system/cppos/ch03-sv39/01-page-number.md
  source_hash: bbfb4cdaf0f7ae3afe51b34f56333ff0f70634521bbc3b80da63289c9fec2255
  translated_at: '2026-12-29T06:10:40+00:00'
  engine: anthropic
  token_count: 1837
---

# From Virtual to Physical Addresses: Working Out an Sv39 Page Number by Hand

[Last time we found the page pool in the kernel](../ch02-frames/07-boot-pages.md). On our machine, the first page was at `0x80400000`. Suppose we borrow two pages and write `Sv39 ok` to just one of them. What do you get if you read a byte from the start of the other one? Remember the `fill(0)` we put in `take()`? You should read a zero.

Now we’d like to give the two pages to two programs and have both programs read from `0x10000`. Here’s the trouble: try passing `0x10000` to the `resolve()` we wrote last time. Where in our page pool would you find an address like that?

## Same index, different arrays

If we asked you to read `first[16]` and `second[16]` instead, that probably wouldn’t seem odd at all. So what if both indices are 16? We’re reading two different arrays. Let’s give each program a table of its own, then. We call the address the program uses a **virtual address**. We use it to calculate an index and look in that program’s own table to find the **physical address** we’ll actually access in memory. We call the correspondence between the two a mapping. The virtual addresses a program can use, together with their mappings and permissions, make up its address space.

We’d rather not spend another eight bytes storing an address just to keep track of each byte, though. We already divided memory into 4096-byte pages last time. Why not just record the start of each page? Suppose you want the character at `0x10003`. Divide the address by the page size, `0x1000`, and we get a quotient of `0x10` (16 in decimal) with a remainder of 3. The quotient is the virtual page number we use to look up the page, and the remainder is the character’s offset within it.

Suppose the first program’s table gives you `0x80404000` as the start of the physical page. Count forward 3 bytes and we read the character at `0x80404003`. If the other program’s table says `0x80407000`, you’ll read `0x80407003` instead. Why did we have to assume a starting address both times? Because the virtual address alone lets you calculate only the page number and offset. It can’t tell you which page the pool lent us.

## Will the table fit in memory

We’ll write our page tables for Sv39, a paging scheme for RV64. We’re passing in a 64-bit address, so where does the 39 in the name come from? Counting from bit 0 at the low end, only bits 0 through 38 are yours to choose freely. The top 25 bits (63 through 39) must all match bit 38. The little experiment below lets you enter only lower-half addresses, so bit 38 and everything to its left are 0. In the upper half, bit 38 and everything to its left are 1. <RefLink :id="1" preview="The Sv39 address format, page table entry width, and multilevel page table walk." />

If we really used one big array as we just proposed, we’d need a slot for every 4 KiB page in both halves of Sv39. Take away the 12 bits for the page offset and we still have 27 bits for the index. Each Sv39 entry takes 8 bytes, so the array alone would take `2^27 × 8` bytes (1 GiB). Before you’ve filled in a single address, the 256 pages we set aside last time can’t hold even a thousandth of the array.

Now look at the `Page::words` we have on hand. One page holds exactly 512 entries, and 9 bits are enough to count from 0 to 511. Let’s use those 27 bits in three steps. We use the highest 9 bits to look in the first table (the root table) and get the location of the middle table from the entry. The middle 9 bits index the middle table. Once we’ve found the bottom-level table, we use the lowest 9 bits to find out which physical page holds the data.

You might be wondering why we’ve added two lookups when one used to do the job. Work out how many pages we need for tables if all we map is the 4 KiB page containing `0x10000`. Entry 0 in the root table points to the middle table, entry 0 in the middle table points to the bottom-level table, and all we use there is entry 16. We can leave every other entry zero. We’ve borrowed just three pages (12 KiB) in all. To map the adjacent `0x11000` too, just fill in entry 17 in the same bottom-level table. We don’t need a single new table page.

Click `0x10000` and see whether the three parts of the virtual page number (`VPN[2]` through `VPN[0]`) match the indices we just calculated. Change the last digit in the input box to 3 and see which field changes.

<CpposPageWalk scene="index" />

Let’s try `0x1fffff` next. The three hexadecimal `f` digits at the end take exactly 12 bits and give us a page offset of 4095. Cover the trailing `fff` and the remaining `0x1ff` is page number 511. The root and middle indices are still both 0, but we’re already at the last entry in the bottom-level table.

Now add one to the address. Divide `0x200000` by 4096 and we get page number 512 and offset 0. Divide that page number by the number of entries in one table, 512, and the quotient is 1 with a remainder of 0 again. The root index hasn’t changed, but we’re now looking at entry 1 in the middle table. We have to find another bottom-level table here before we can look at its entry 0. Later, when we write a string across `0x200000`, we’ll write just six bytes and still end up switching even the table that holds the page numbers.

## Putting these numbers into the project from the last station

In your terminal, open the header we shared with the linker script last time. We’ll keep using C++23. If you’ve opened a new terminal, remember to put LLVM 20 from Station 1 back on your search path.

```bash
cd ~/cppos-lab/mine
```

Add `#    include <bit>` under `#    include <stdint.h>`, keeping it inside the `#ifdef __cplusplus` guard so the linker script won’t see the C++ header. Then insert the following definitions between `kStackAlignment` and `kKernelText` to reserve the range from `0x10000` up to but not including `0x400000` for the user programs we’ll load later.

```cpp
CPPOS_LAYOUT(uintptr_t, kImageBegin, 0x10000);
CPPOS_LAYOUT(uintptr_t, kImageEnd, 0x400000);
```

Keep `#undef CPPOS_LAYOUT` and replace everything after it through the end of the file with the following code. We allocate memory for user programs only in the first 8 MiB at the low end of the address range, and we deliberately leave the very first page empty. `kUserTop` is our own upper bound on the user region. That address itself is off limits. This is separate from how large an address Sv39 can represent.

```cpp
#ifdef __cplusplus
inline constexpr unsigned  kPageShift      = std::countr_zero(kPageSize);
inline constexpr size_t    kPageCount      = 256;
inline constexpr size_t    kEntriesPerPage = kPageSize / sizeof(uint64_t);
inline constexpr uintptr_t kUserTop        = 0x800000;
inline constexpr size_t    kStackPages     = 4;

static_assert(std::has_single_bit(kPageSize));
static_assert(kPageSize * kEntriesPerPage == kKernelRegion);
static_assert(kKernelText % kKernelRegion == 0);
static_assert(kKernelStack % kStackAlignment == 0);
static_assert(kImageBegin % kPageSize == 0 && kImageBegin < kImageEnd);
static_assert(kStackPages > 0 && kStackPages < kUserTop / kPageSize);
static_assert(kImageEnd < kUserTop - (kStackPages * kPageSize));
}
#endif
```

Write 4096 in binary and you’ll see a single 1 followed by 12 zeros. We use `std::has_single_bit`, available since C++20, to check that there’s just one 1. Then we have `std::countr_zero` count consecutive zeros from the low end. The resulting 12 is how many bits we shift right to divide by the page size. <RefLink :id="2" preview="countr_zero counts consecutive zeros from the least significant bit of an unsigned integer." /> <RefLink :id="3" preview="The C++20 bit header also provides has_single_bit." />

Read the last assertion again. If we reserve 4 pages for the stack working down from the top of the user region, will the area where we load the user program overlap the stack? The compiler can now work that out for us. As for the physical pages for the user stack, we haven’t allocated even one yet.

## Checking our arithmetic with the compiler

Try this yourself: if we get a right shift wrong by one bit, which of the addresses we just worked out will catch the error? We’ll keep the exercise outside the project so we don’t have to change the kernel’s startup code.

```bash
mkdir -p ~/cppos-lab/lab
```

```cpp
#include "kernel/memory/page_config.h"

constexpr unsigned kIndexBits = std::countr_zero(memory::kEntriesPerPage);
constexpr unsigned kMiddleShift = memory::kPageShift + kIndexBits;
constexpr unsigned kRootShift = kMiddleShift + kIndexBits;
static_assert(std::has_single_bit(memory::kEntriesPerPage));

constexpr size_t index_of(uintptr_t address, unsigned shift) {
    return (address >> shift) & (memory::kEntriesPerPage - 1U);
}

static_assert(index_of(0x10003, memory::kPageShift) == 16);
static_assert(index_of(0x1fffff, memory::kPageShift) == 511);
static_assert(index_of(0x200000, memory::kPageShift) == 0);
static_assert(index_of(0x200000, kMiddleShift) == 1);
static_assert(index_of(0x80200000, kRootShift) == 2);
```

Why do we still need a bitwise AND with 511 after the right shift in `index_of`? Try shifting `0x200000` right by 12 bits. The result, 512, is already outside the array. Only the low 9 bits of 511 are 1, so the bitwise AND strips off exactly the 1 that belongs to the middle table. The remaining 0 is the index in the bottom-level table. Let’s have the compiler work through all those addresses.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsyntax-only ../lab/vpn.cpp && echo OK
```

If you see `OK`, all the assertions held. Now change `kMiddleShift` in the exercise to 22 and rerun the same command. Shift `0x200000` right by 22 bits and you get 0. You should be able to spot the expected value of 1 in the error message. Once you’ve checked, restore the original addition in `kMiddleShift`. That puts `kRootShift` back to its original value too.

::: warning We can’t use 0x10000 as a pointer yet
All we’ve done is calculate indices. We don’t even have a root table yet! Even once we’ve filled the tables in, we’ll have to look things up with our own C++ functions. Dereference `0x10000` directly in a Linux process and you’ll use the mappings Linux set up for that process, which have nothing to do with the tables we wrote by hand.
:::

We’ve deliberately saved one more number for last. Click the kernel entry address, `0x80200000`. We’re looking at entry 2 in the root table and entry 1 in the middle table. [Next time we’ll stop at the middle table](./02-kernel-tree.md) and see why we don’t need to borrow another page.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA, Version 1.13 · Sv39: Page-Based 39-bit Virtual-Memory System" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::countr_zero" url="https://en.cppreference.com/w/cpp/numeric/countr_zero.html" />
  <ReferenceItem :id="3" author="cppreference" title="Standard library header bit (C++20)" url="https://en.cppreference.com/w/cpp/header/bit.html" />
</ReferenceCard>
