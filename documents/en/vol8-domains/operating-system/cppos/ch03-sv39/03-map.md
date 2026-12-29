---
title: "Mapping One Page with `map` When a Branch Is Missing"
description: "We map a page at 0x10000 starting from root entry 0, deliberately leave only two pages free, then check the original table and free page count after the allocation fails."
chapter: 3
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
  source: documents/vol8-domains/operating-system/cppos/ch03-sv39/03-map.md
  source_hash: 761d608835bb012974208e693e976b40ce8cf2bc60ecb25219b8f31ac3b6dc5c
  translated_at: '2026-12-29T06:12:21+00:00'
  engine: anthropic
  token_count: 1844
---

# Mapping One Page with `map` When a Branch Is Missing

We have 254 pages left after `create()`. How many do you think we’ll have once we’ve mapped a page at `0x10000`? Looking only at [the page pool we wrote earlier](../ch02-frames/03-pool.md), we might just subtract 1 from 254. But look at [the root table we just filled in](./02-kernel-tree.md). Only entry 2, the one leading to the kernel, has anything in it. There isn’t even a middle table under entry 0, the one we need to look up.

So besides the data page, we’ll need two more pages for a middle table and a bottom-level table. That leaves us with 251 pages. But what if the pool has only two pages left? We get the data page and the middle table, then come up short on the bottom-level table. Once `map` returns `false`, we want you to find that root entry 0 is still zero and you can still borrow both of those pages from the pool.

## Getting code into a freshly allocated page

At the last station, every page we borrowed was full of zeros. When we load code for a user program, we still have to fill in the first few bytes. Create `base/bytes.hpp`. Keep `bytes.cpp` in the same directory, the one that supplies runtime functions for the kernel. Each file has its own job.

```bash
cd ~/cppos-lab/mine
```

```cpp
#pragma once

#include <stddef.h>

#include <algorithm>

inline void CopyBytes(void* target, const void* source, size_t size) noexcept {
    if (size != 0) {
        std::copy_n(static_cast<const unsigned char*>(source), size,
                    static_cast<unsigned char*>(target));
    }
}
```

A single element of `Page::words` takes up 8 bytes. If we used the element count directly as a byte count, we’d copy the wrong length. Here we convert both ends to pointers to `unsigned char`, so the number of elements `std::copy_n` copies is the number of bytes. Make sure the source and destination are two valid, nonoverlapping regions of memory. If you omit the initial data and length when calling `map`, the default length is 0 and we don’t even need to call `std::copy_n`. <RefLink :id="1" preview="Using copy_n in C++23 to copy a specified number of elements from a starting position." />

Now open `kernel/memory/space.cpp`. Find `#include "kernel/drivers/console.hpp"` and add this line before it:

```cpp
#include "base/bytes.hpp"
```

Next, find `using OwnedPage = ...` and insert the following function after it, before the `}` that closes the unnamed namespace.

```cpp
uint64_t permissions(Access access) {
    switch (access) {
    case Access::kWrite:
        return kLeaf | kUser | kWrite;
    case Access::kExecute:
        return kLeaf | kUser | kExecute;
    case Access::kRead:
        return kLeaf | kUser;
    }
    return 0;
}
```

Expand `kLeaf` and you’ll see it already includes `kRead`. So choosing `kWrite` here gives us read and write access, while `kExecute` gives us read and execute access. We haven’t given the user program a page it can both modify and execute. How do we get the code in there, then? You’ll see at the end of `map`. When we copy the code into the physical page we just borrowed, the user program doesn’t have a mapping for it yet.

## Which slot to remember when part of the tree is missing

Suppose all you want to do is read one byte at `0x10000`, and root entry 0 is empty. If we borrowed a page to fill every gap we found, couldn’t even a read from a nonexistent address eat into the page pool? We’ve given `walk` a parameter called `allocate` so it can add tables only when we’re creating a mapping.

Add the following `walk` after the closing brace of `Space::satp`. Let’s walk through the case where `allocate` is `false` first, skipping the body of `if (entry == 0 && allocate)` for now.

```cpp
uint64_t* Space::walk(uintptr_t address, bool allocate) const {
    if (!root_ || address < memory::kPageSize || address >= memory::kUserTop) {
        return nullptr;
    }
    Page* table = root_.get();
    Tree branch;
    uint64_t* link = nullptr;
    for (unsigned shift = kRootShift; shift > memory::kPageShift; shift -= kIndexBits) {
        auto& entry = table->words[index_of(address, shift)];
        if (entry == 0 && allocate) {
            auto* next = Pages::self().take();
            if (!next) {
                return nullptr;
            }
            if (!branch) {
                branch.reset(next);
                link = &entry;
            } else {
                entry = encode(next) | kValid;
            }
            table = next;
        } else if ((entry & (kValid | kRead)) == kValid) {
            table = frame(entry);
        } else {
            return nullptr;
        }
    }
    if (link) {
        *link = encode(branch.release()) | kValid;
    }
    return &table->words[index_of(address, memory::kPageShift)];
}
```

Write the values of `shift` down on paper. We use 30 for the root table and 21 for the middle table. Once we’re down to 12, we don’t enter the loop again. Our user pages are all 4 KiB, so inside the loop we accept only valid branches with `R` clear. If we hit an empty entry or we’re already at a leaf, all we can do is return `nullptr`. Only after we’ve made it through the loop does `table` point to the bottom-level table.

Now look at the address-of operator `&` in the `return`. Whether you pass in `0x10000` or `0x10003`, we get the address of entry 16 in the bottom-level table. Even if it’s still zero, we’ve found a place to write a page number. What should we do with an empty entry? That depends on whether you want to fill in a new mapping or read an existing one.

Now set `allocate` to `true` and start down from the empty root entry 0. Once we’ve borrowed a middle table, `branch.reset(next)` puts the local `branch` in charge of it, while `link` records the address of root entry 0. Draw the two pointers on paper and you’ll see the difference. One points to the table we just borrowed, the other to the empty entry we’ll fill in later. At this point `table` already points to the middle table, but root entry 0 is still zero.

On the second pass through the loop, the slot we need to fill is entry 0 in the middle table. If we get a bottom-level table, we can safely write its page number there right away because the new middle table is still unreachable from the root. Only after the loop do we write the middle table’s page number to `*link`. What if the pool runs dry instead? Can you find a single line before `return nullptr` that changed the root table? The local `branch` returns the middle table using [the deleter we wrote last time](./02-kernel-tree.md), and we don’t have to go back and clear the root entry. <RefLink :id="2" preview="At destruction, unique_ptr calls the deleter for an object it still owns." />

Here’s another path to try yourself. We’ve already mapped `0x10000` and now want to map `0x200000`. On the first pass through the loop we just follow the root entry. We don’t hit a gap until the second pass. Which entry does `link` remember? This time it points to entry 1 in the existing middle table, and `branch` has just one bottom-level table to look after.

## When to hand over the data page

Keep adding code at the end of the file. So far we’ve looked only at borrowing tables. What if we waited until `walk` had attached the missing branch to borrow the data page and then couldn’t get one? Let’s just borrow the data page before calling `walk`.

```cpp
bool Space::map(uintptr_t address, Access access, const void* bytes, size_t size) {
    const auto kFlags = permissions(access);
    if (address % memory::kPageSize != 0 || size > memory::kPageSize || (size != 0 && !bytes) ||
        kFlags == 0) {
        return false;
    }
    OwnedPage page(Pages::self().take());
    if (!page) {
        return false;
    }
    auto* entry = walk(address, true);
    if (!entry || *entry != 0) {
        return false;
    }
    CopyBytes(page.get(), bytes, size);
    *entry = encode(page.release()) | kFlags;
    return true;
}
```

Compare `0x10003` with `0x10000` as you read the code. The former is 3 bytes past the start of the page, so we reject it at the remainder check. If you try mapping `0x10000` again, `walk` still finds entry 16, but `*entry` is no longer zero. We leave it to the local `OwnedPage` to return the page we just borrowed. The original data and permissions stay intact. Only once we’ve found an empty bottom-level entry do we copy the initial contents and hand over the data page with `page.release()`. From then on, the tree’s deleter is responsible for returning it.

::: warning This code assumes one caller at a time
When `walk` attaches the branch, we haven’t written a page number into the leaf yet. That has to wait until `map` finishes copying the initial contents. For now, no other code is modifying this tree concurrently. If you let two processors map the same page at the same time, both might see an empty leaf entry. A local `unique_ptr` alone can’t decide which one gets to write it.
:::

## Deliberately leaving ourselves one page short

Create `short.cpp` in `~/cppos-lab/lab/` and write the following experiment. We deliberately put `Check(root->words[0] == 0)` before we return the other pages. Even if the free page count is back to 2, we still need to make sure the root doesn’t contain an address pointing to a page we’ve already returned.

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <array>
#include <cstdio>

int main() {
    auto& pool = Pages::self();
    Space space;
    Check(space.create());
    auto* root = pool.resolve((space.satp() & ((1ULL << 44) - 1)) << 12);
    Check(root != nullptr);
    std::array<Page*, memory::kPageCount> held{};
    size_t count = 0;
    while (pool.available() > 2) {
        auto* page = pool.take();
        Check(page != nullptr);
        held[count++] = page;
    }
    Check(!space.map(memory::kImageBegin, Access::kWrite));
    Check(root->words[0] == 0);
    Check(pool.available() == 2);
    while (count != 0) {
        Check(pool.release(held[--count]));
    }
    Check(space.map(0x10000, Access::kWrite));
    Check(!space.map(0x10000, Access::kRead));
    std::printf("%zu\n", pool.available());
    Check(space.map(0x11000, Access::kRead));
    std::printf("%zu\n", pool.available());
    Check(space.map(0x200000, Access::kExecute, "rx", sizeof("rx")));
    std::printf("%zu\n", pool.available());
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/short.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/short && ../lab/short
```

We got 251, 250, and 248 free pages in that order. The count dropped by just one in the middle because `0x11000` is right next to the original page and we can reuse even the bottom-level table. At `0x200000`, we need another bottom-level table, so we use one more page besides the data page that holds `"rx"`.

If your first count is 250, check whether you’ve already called `page.release()` too early by the time the duplicate mapping returns `false`. If root entry 0 didn’t stay zero, go back to `if (!branch)`. That’s where we should remember `&entry`. Don’t assign to `entry` just yet!

Now count off two bytes starting at `0x10fff`. The first falls on the writable page we just mapped, but the second lands at the read-only `0x11000`. Can we wait until we’ve written the first byte to say the write won’t work? [Next time we’ll give `write` the entire request](./04-copy.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="cppreference" title="std::copy_n" url="https://en.cppreference.com/w/cpp/algorithm/copy_n.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr.html" />
</ReferenceCard>
