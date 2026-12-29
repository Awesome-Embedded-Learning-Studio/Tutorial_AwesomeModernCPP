---
title: "Building a Page Table Tree for the Kernel with Identity Mappings"
description: "We use two tables to record two 2 MiB mappings for the kernel, then follow the root table to the code and data entries on Linux."
chapter: 3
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
  source: documents/vol8-domains/operating-system/cppos/ch03-sv39/02-kernel-tree.md
  source_hash: d71ba9edd8ead8fbe33dc8bb1c6772ea7b1e8785fdc6bf1acbbae8fa46bc90e3
  translated_at: '2026-12-29T06:10:40+00:00'
  engine: anthropic
  token_count: 2288
---

# Building a Page Table Tree for the Kernel with Identity Mappings

We want a page of memory for `0x10000`, so why are we starting at `0x80200000` instead? Suppose you mapped only `0x10000` and told the processor to fetch the next kernel instruction using our tables. Take an address near the kernel entry point and [calculate the root index](./01-page-number.md). You get 2. But we’ve touched only entry 0! The processor couldn’t even fetch the kernel’s instructions.

Remember the starting address we gave `.text` in the linker script? The kernel’s first instruction is already at `0x80200000`. When the processor looks up `0x80200000`, we want the physical address it gets back to still be `0x80200000`. When you write to the page pool starting at `0x80400000`, the data also has to go to the same place as before. We call a mapping where the virtual and physical addresses are equal an **identity mapping**.

Then why go to all the trouble of looking up the address? If someone tries to write data to that same address, we don’t want them changing the instructions we’re executing. A few bits in the page table are there specifically to control access permissions. When we build another page table for a different program, we just need to put the original addresses and permissions in its entries too. There’s no need to copy the kernel’s code and data.

## Putting a physical address directly in the middle entry

Work out how big `kKernelRegion` is with its value of `0x200000`. That’s exactly `512 × 4096` bytes. If we filled in mappings 4 KiB at a time, the kernel code alone would fill an entire bottom-level table. Since the physical addresses throughout the region are contiguous and all use the same permissions, can we record the starting address directly in the middle table?

Sv39 lets us do just that. Look at the low four bits of an entry. `V` is the valid bit, and `R`, `W`, and `X` control reading, writing, and execution. Once we’ve filled in the page number, if we set only `V` to 1, the page walk has to use the page number to find the next table. If a legal, valid entry also has `R` or `X` set, we’ve reached the end of the walk. That’s what we call a **leaf entry**. Don’t set `W` without `R`. The specification reserves that combination, and the processor will raise a page fault if it encounters it. <RefLink :id="1" preview="Alignment and read, write, and execute permissions for leaf entries at each level of Sv39." />

When we find a leaf in the middle table, the 9 bits we’d have used to index the bottom-level table join the low 12 bits to form a 21-bit offset within a large page. So both the virtual and physical starting addresses must be aligned to 2 MiB. Try `0x80201234`. Entry 2 in the root table points to the middle table, entry 1 there gives us `0x80200000`, and adding the offset `0x1234` brings us right back to the original address.

Farther along, at `0x80400000`, we’re at entry 2 in the middle table. Compare the two address checks in `scripts/kernel.ld`. Why won’t we let the end of `.rodata` go beyond `kKernelData`, or the stack top go beyond the end of the second large page? Because we allow only reads and execution on the first large page. It’s the second one we can write to. If the stack top went out of bounds, we might not even find a mapping when we pushed something onto the stack.

## A root for each tree

Create `kernel/memory/space.hpp`. Follow the entries down from the root table and each can have a next-level table of its own, so we also call the entire page table a tree. We’ll have one `Space` manage each tree. This time we’ll call just `create`, `satp`, and `reset`, but we’ve declared the functions we’ll use to add user pages later here too.

```bash
cd ~/cppos-lab/mine
```

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <memory>

#include "kernel/memory/pages.hpp"

enum class Access : uint8_t {
    kRead,
    kWrite,
    kExecute,
};

class Space {
public:
    [[nodiscard]] bool create();
    void reset() { root_.reset(); }
    [[nodiscard]] uintptr_t satp() const;
    [[nodiscard]] bool map(uintptr_t address, Access access, const void* bytes = nullptr,
                           size_t size = 0);
    [[nodiscard]] bool read(void* dest, uintptr_t source, size_t size) const;
    [[nodiscard]] bool write(uintptr_t dest, const void* source, size_t size) const;
    [[nodiscard]] bool string(char* dest, uintptr_t source, size_t capacity) const;

private:
    struct ReleaseTree {
        void operator()(Page* table) const noexcept;
    };
    using Tree = std::unique_ptr<Page, ReleaseTree>;
    [[nodiscard]] uint64_t* walk(uintptr_t address, bool allocate) const;
    [[nodiscard]] bool check(uintptr_t address, size_t size, bool writing) const;
    Tree root_;
};
```

Last time we put a `unique_ptr` in charge of one page, which it returned when we left the braces. Now `root_` manages the pointer to the root table. But if you return only the root table, who’s going to know where the middle table underneath it went? We’ve given it a different deleter, `ReleaseTree`, and put that deleter in charge of following the entries down too.

Create `kernel/memory/space.cpp`. Add the code from here on to this file in order. We’ll bring over the `index_of` we checked in the previous article, then try encoding an address in a page table entry.

```cpp
#include "kernel/memory/space.hpp"

#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <bit>
#include <memory>
#include <span>
#include <utility>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"

namespace {
constexpr uint64_t kValid    = 1U << 0U;
constexpr uint64_t kRead     = 1U << 1U;
constexpr uint64_t kWrite    = 1U << 2U;
constexpr uint64_t kExecute  = 1U << 3U;
constexpr uint64_t kUser     = 1U << 4U;
constexpr uint64_t kAccessed = 1U << 6U;
constexpr uint64_t kDirty    = 1U << 7U;
constexpr uint64_t kLeaf     = kValid | kRead | kAccessed | kDirty;
constexpr unsigned kPpnShift = 10;
constexpr unsigned kIndexBits = std::countr_zero(memory::kEntriesPerPage);
constexpr unsigned kMiddleShift = memory::kPageShift + kIndexBits;
constexpr unsigned kRootShift = kMiddleShift + kIndexBits;
constexpr uintptr_t kSatpSv39 = 8ULL << 60U;
static_assert(std::has_single_bit(memory::kEntriesPerPage));

constexpr size_t index_of(uintptr_t address, unsigned shift) {
    return (address >> shift) & (memory::kEntriesPerPage - 1U);
}

constexpr uint64_t encode(uintptr_t address) {
    return (address >> memory::kPageShift) << kPpnShift;
}

uint64_t encode(const Page* page) {
    return encode(reinterpret_cast<uintptr_t>(page));
}

Page* frame(uint64_t entry) {
    auto* page = Pages::self().resolve((entry >> kPpnShift) << memory::kPageShift);
    Require(page != nullptr, "invalid physical frame");
    return page;
}
```

Why shift right by 12 bits only to shift left by 10? Work through `0x80200000` on paper. Dropping the low 12 bits gives us a physical page number (PPN) of `0x80200`. The field for the page number starts at bit 10 in the entry, so putting it there gives us `0x20080000`. Set `V`, `R`, `X`, `A`, and `D` to 1 for the code page and the entry becomes `0x200800cb`. If we just wrote the bitwise OR of the page’s starting address and the permissions, decoding it the way `frame` does would give us the wrong address.

For now we aren’t using `A` and `D` to track which pages have been accessed or written to, so we set both bits to 1 when filling in a leaf entry. Notice that even though the code page has `D` set, `W`, which controls whether we can write it, is still 0. We also left `U` off both kernel leaf entries. Once paging is enabled, programs in user mode won’t be able to use those entries to access the kernel.

What about the other direction? In supervisor mode, where the kernel runs, can we just use a user address to read data? Once paging is enabled, that also depends on the supervisor control bit `SUM`. As long as it’s zero, we can’t load data directly from that user address even if the user page has `R` set to 1. And even with `SUM` enabled, the processor in supervisor mode can’t fetch instructions from user pages. Right now we haven’t even enabled paging. To read user data later, we’ll check `U` ourselves and then look up the page in the pool.

## How many pages Tree has to return

Keep going in the same file. We’ll use the same `ReleasePage` we wrote in `boot/kernel.cpp` last time. Leave the definition in that file too until we change the boot experiment. The `}` after `using` below closes the unnamed namespace we just opened.

```cpp
struct ReleasePage {
    void operator()(Page* page) const noexcept {
        Require(Pages::self().release(page), "invalid page release");
    }
};
using OwnedPage = std::unique_ptr<Page, ReleasePage>;
}

void Space::ReleaseTree::operator()(Page* table) const noexcept {
    for (const auto kEntry : table->words) {
        if ((kEntry & kValid) == 0) {
            continue;
        }
        if ((kEntry & kRead) == 0) {
            (*this)(frame(kEntry));
        } else if ((kEntry & kUser) != 0) {
            ReleasePage{}(frame(kEntry));
        }
    }
    ReleasePage{}(table);
}
```

Follow the indices we worked out earlier. The only valid entry in the root table is entry 2. Since its `R` is 0, we call the deleter again with the address of the middle table. In the middle table, entries 1 and 2 both have `R` set to 1 and `U` set to 0. Which branch can we take? Neither. The kernel was running before we borrowed any table pages. We can hardly return it to the pool! At the end of the middle table’s loop, we return the middle table. Only after going back out and checking the remaining root entries do we return the root table itself.

::: warning When R alone is enough to identify a leaf
Every leaf entry we create with `kLeaf` allows reads. Even code pages have `R` set. Sv39 also allows execute-only pages. To support those, you’d need to change the leaf checks in both the page walk and the cleanup code. `frame` recognizes only pages lent out by the pool. Don’t ask it to decode the kernel’s large-page entries.
:::

## Putting both address ranges in their places

Now add `create`. We wait until we have both pages before filling anything in. The `take` from the last station has already zeroed the pages, so we need to write just three entries across the two tables.

```cpp
bool Space::create() {
    if (root_) {
        return false;
    }
    Tree root(Pages::self().take());
    Tree supervisor(Pages::self().take());
    if (!root || !supervisor) {
        return false;
    }
    constexpr auto kRoot = index_of(memory::kKernelText, kRootShift);
    constexpr auto kText = index_of(memory::kKernelText, kMiddleShift);
    constexpr auto kData = index_of(memory::kKernelData, kMiddleShift);
    static_assert(kRoot == index_of(memory::kKernelData, kRootShift) && kText != kData);
    supervisor->words[kText] = encode(memory::kKernelText) | kLeaf | kExecute;
    supervisor->words[kData] = encode(memory::kKernelData) | kLeaf | kWrite;
    root->words[kRoot] = encode(supervisor.release()) | kValid;
    root_ = std::move(root);
    return true;
}

uintptr_t Space::satp() const {
    if (!root_) {
        return 0;
    }
    return kSatpSv39 | (reinterpret_cast<uintptr_t>(root_.get()) >> memory::kPageShift);
}
```

Compare `supervisor.release()` with the `pool.release(page)` we used last time. The latter returns a page to the pool. The C++23 `unique_ptr::release()` we call here just hands over the pointer, and the original smart pointer gives up responsibility for it. We encode the pointer and write it into the root table. From then on, `ReleaseTree` can follow entry 2 in the root to find the middle table. If you used `get()` instead, the local variable `supervisor` would still be responsible for returning the middle table and would do so as soon as we left `create`. <RefLink :id="2" preview="unique_ptr::release returns the original pointer and gives up ownership." />

How will the processor know where the root table is? Later we’ll give it the root table’s physical page number in the `satp` register. Look at the value calculated by the function of the same name. An 8 in the top 4 bits selects Sv39, the bits in the middle reserved for the address space identifier are all zero, and the low 44 bits hold the root page number. The function ends at `return`. You won’t find a single instruction writing a register here.

## Reading both entries without waiting for a boot

Create `root.cpp` in `~/cppos-lab/lab/` and write a little program. On Linux we’ll use page addresses in our process in place of physical addresses, encoding and decoding them by the same rules. You can pass the recovered addresses to `Pages::resolve`, but don’t mistake them for physical addresses on RV64.

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <cstdio>

int main() {
    auto& pool = Pages::self();
    Space space;
    Check(space.create());
    Check(!space.create());
    auto* root = pool.resolve((space.satp() & ((1ULL << 44) - 1)) << 12);
    Check(root != nullptr);
    auto* middle = pool.resolve((root->words[2] >> 10) << 12);
    Check(middle != nullptr);
    Check(middle->words[1] == 0x200800cb);
    Check(middle->words[2] == 0x201000c7);
    std::printf("%zu\n", pool.available());
    space.reset();
    std::printf("%zu\n", pool.available());
}
```

We’ll borrow `Require` and the page access checks from `test/poison.cpp` at the last station. Go back to the project root to compile. We’ll use the same approach for the next few experiments.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/root.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/root && ../lab/root
```

We had 254 pages left after building the tables and were back to 256 after `reset`. Do the math: we spent just 8 KiB on tables to record two mappings of 2 MiB each. If the check stops at `middle != nullptr`, see whether the root index is 2 and whether `supervisor` gave up ownership. If the only difference is `cb` versus `c7` at the end of an entry, take the bitwise XOR of the two numbers. The difference, `0x0c`, is exactly the execute and write bits.

Add `Check(root->words[0] == 0);` before `space.reset()` and run it again. We haven’t touched entry 0 yet. [Next time, we’ll add user pages here](./03-map.md). If you put the check after `reset`, we’ll already have returned the root table.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA · satp, Virtual Address Translation Process, Sv39" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::unique_ptr::release" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/release.html" />
</ReferenceCard>
