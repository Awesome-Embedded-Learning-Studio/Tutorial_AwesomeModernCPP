---
title: "Tearing Down a Page Table Tree: Returning User Pages Level by Level and Keeping Identity-Mapped Memory"
description: "We trace the page counts for two Space objects back to the recursive deleter and check which pages come back on reset, move assignment, and repeated runs that exhaust the pool."
chapter: 3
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
  source: documents/vol8-domains/operating-system/cppos/ch03-sv39/06-release.md
  source_hash: f808f793d7c67441d0829ed8fbe3b8aa498b17384bb9432e7cf2a44e95b57f0c
  translated_at: '2026-12-29T06:14:20+00:00'
  engine: anthropic
  token_count: 1881
---

# Tearing Down a Page Table Tree: Returning User Pages Level by Level and Keeping Identity-Mapped Memory

[Near the end of `test_ranges()` last time](./05-two-spaces.md), we wrote `first.reset()`. How many pages do you think it returned to the pool? `first` mapped three pages for the user program and used another for its own root table. It also mapped 2 MiB each for the kernel’s code and data. If we returned all the memory reachable from the root table, our little 256-page pool couldn’t hold it.

Now think about the RV64 kernel again. Follow entry 2 down from the root and you’ll find the kernel data starting at `0x80400000`. That’s exactly where we found the page pool at the last station. Even the root table itself came from that pool. What would we be returning if we followed the kernel data mapping to give back pages?

## Which pages we actually borrowed

Let’s list `first.create()` and the three successful calls to `first.map` in order. Remember the deliberately repeated mapping last time? The data page it borrowed went back when it returned failure, so we don’t need to count it.

| Call just completed | Pages retained from the pool by this call | Total pages held by `first` |
| --- | --- | ---: |
| `create()` | Root table and kernel middle table | 2 |
| `map(0x1ff000, ...)` | User middle table, first bottom-level table, and one data page | 5 |
| `map(0x200000, ...)` | Second bottom-level table and one data page | 7 |
| `map(0x201000, ...)` | Page holding `rx` | 8 |

Look at the last two rows. Both calls mapped one more page, so why did one need two pages and the other just one? `0x200000` uses entry 1 in the middle table, and we had to supply a bottom-level table for it. By the time we get to `0x201000`, we can reuse the bottom-level table we just borrowed.

Where did the kernel’s 4 MiB of mappings go, then? When we filled in the leaf entries, all we did was encode the addresses we’d already set in the linker script. We never asked `Pages::take()` for two 2 MiB chunks of memory. Whichever tree you destroy, you don’t have to return them. But `create` did borrow the middle table holding the kernel’s leaf entries, so we have to return that.

Now look at `second`. Besides `create`, it had just one successful mapping, at `0x200000`, so it uses five pages. With both trees around, that leaves `256 - 8 - 5 = 243` pages. Once `first.reset()` returns the eight pages it borrowed, we should see 251 pages. Don’t get so caught up in counting pages that you forget to check we can still read the original contents through `second`.

## Letting the program do the subtraction

Create `release.cpp` in `~/cppos-lab/lab/`. Let’s have the program print the page counts we just worked out. We deliberately put a `B` at `0x200000` in `second` so we can read it after destroying the tree in `first`.

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <cstdio>
#include <utility>

int main() {
    auto& pool = Pages::self();
    auto show = [&pool] { std::printf("%zu\n", pool.available()); };
    {
        Space first;
        Space second;
        Check(first.create() && second.create());
        Check(first.map(0x1ff000, Access::kWrite));
        Check(first.map(0x200000, Access::kWrite));
        Check(first.map(0x201000, Access::kExecute, "rx", 3));
        Check(second.map(0x200000, Access::kWrite, "B", 2));
        show();
        first.reset();
        show();
        char byte{};
        Check(!first.read(&byte, 0x200000, 1));
        Check(second.read(&byte, 0x200000, 1) && byte == 'B');
        first.reset();
        Check(pool.available() == 251);
        const auto root = second.satp();
        Space next = std::move(second);
        Check(second.satp() == 0 && next.satp() == root);
        Check(first.create());
        show();
        first = std::move(next);
        Check(next.satp() == 0 && first.satp() == root);
        Check(first.read(&byte, 0x200000, 1) && byte == 'B');
        show();
    }
    show();
    Check(pool.available() == memory::kPageCount);
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/release.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/release && ../lab/release
```

We got 243, 251, 249, 251, and 256 in that order. We worked out the first two numbers, so why is the third down by two pages again? Look at the two lines with `std::move`. In between them, we called `first.create()` again. We borrowed a fresh root table and kernel middle table for `first`, bringing the free page count down from 251 to 249.

Both lines have an equals sign, but notice the extra type name at the beginning of `Space next = std::move(second)`. This is where we create `next`, so we’re using move construction. The tree that used to belong to `second` now belongs to `next`, and `second` no longer has a root. Look at the checks right afterward. `second.satp()` returns 0, while `next.satp()` is still the `root` we recorded earlier.

It’s a different story at `first = std::move(next)`. If we wrote the assignment with raw pointers and just put the root address from `next` into `first`, we’d lose track of the two pages we just borrowed. Our `Space` uses a `unique_ptr` to manage the root. When we use its move assignment in C++23, the tree `first` used to own goes to the deleter, and `first` takes over the tree that belonged to `next`. <RefLink :id="1" preview="The object managed by a unique_ptr and its deleter." /> <RefLink :id="3" preview="Move assignment transfers the managed pointer as if by reset(r.release())." />

Neither move requires us to copy the page holding `B`. Even the root table’s page number is unchanged, and `first`, which now owns it, can still read `B` at `0x200000`. We saw 251 for the second time because those two newly borrowed pages went back. Only once we left the braces and `first` returned the last five pages did the free page count go back to 256.

## Taking the deleter one step at a time

Open `kernel/memory/space.cpp` and find [the `ReleaseTree` we put in when we built the tables](./02-kernel-tree.md). If you only followed the kernel mappings through it back then, let’s pick `0x201000` this time and start at the root. You’ve already written the code below. Don’t add it at the end of the file again.

```cpp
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

What exactly does `(*this)(frame(kEntry))` call? Look back at the function name. The function we’re writing is `operator()` itself. Root entry 0 points to the user middle table, so here we call the same deleter again, this time passing the user middle table as `table`. We call this technique of a function calling itself recursion.

Once we finish with the branch under entry 0 in the middle table, we still need to check entry 1 there. Call `(*this)` again with the address it points to and you’re at the second bottom-level table. Entry 0 points to the data for `0x200000`, and entry 1 points to the page holding `rx`. Both entries have `R` and `U` set to 1, so we return the pages directly. We mustn’t go on interpreting the bytes of `rx` as page table entries.

Why do we put `ReleasePage{}(table)` outside the loop? Move it before the loop and the very next `table->words` will read a page we’ve already returned. That’s exactly the kind of access we asked the address checker ASan to catch last time. If we wait for the bottom-level loop to finish before returning its table, we can go back to the middle table and carry on walking it.

When we reach root entry 2, we recurse there too. But both kernel leaf entries have `R` and no `U`, so the loop doesn’t even call `frame(kEntry)` for them. Remember `0x80400000` from the beginning? That’s right at the start of the pool when we run our kernel. If the root table got the very first page, following the kernel data mapping to return a page would return the very root table we haven’t finished walking yet!

::: warning What if we want to share user pages later
Every `map` borrows a fresh page for now, so when we see a leaf entry with `U` set, we can return the page it points to. But in Sv39, `U` controls access permissions. If you let two user mappings point to the same page, destroying the first tree would return a page the second is still using. We’d need to track who’s still using it separately.

Once the processor starts using the page tables too, we’ll have to wait until we’ve left the old address space and invalidated the old mappings cached by the processor before returning pages. Otherwise we might lend a page to another program while the processor can still access it through a cached old mapping. <RefLink :id="4" preview="Writing satp doesn’t automatically flush cached address translations. The specification provides a separate SFENCE.VMA instruction." />
:::

## How to spot a missing page on each round

Go back to the end of `main` in `test/space.cpp`. We start at `0x1000`, advance by one page (4096 bytes) after each successful mapping, and stop only when `map` fails. Can you work out when we’ll exhaust the pool? The root table and kernel middle table take two pages, and the user middle table and one bottom-level table take two more. The remaining 252 pages let us fill entries 1 through 252 in the bottom-level table. We’re still a long way from needing another table.

That’s why we expect 0 free pages when `map` fails. But if we forgot to return a page each time, we could still exhaust the pool on the next round by mapping one fewer page. Look at the `Check(Pages::self().available() == memory::kPageCount)` after the outer loop has run three times. We want to wait until even the last `space` has been destroyed before asking whether the pool has 256 pages to lend again.

```bash
cd ~/cppos-lab/mine
cmake --build build-03 --target host_pages host_space
ctest --test-dir build-03 -R '^host\.' --output-on-failure
```

If the count goes wrong only after move assignment, check that the member managing the root in `Space` is still `Tree root_`. If `reset` immediately trips a `Check` in `test/poison.cpp`, look back for a branch that returns the same page twice. In particular, check that we haven’t accidentally returned a page a kernel leaf points to. The second `first.reset()` in our standalone experiment operates on an empty root. Normally there’s no need to call the deleter again. <RefLink :id="2" preview="unique_ptr::reset calls the deleter only if the original pointer is non-null." />

On Linux we can print the free page count whenever we like. [Next time we’ll go back to `KernelMain` on RV64](./07-software-walk.md) and wait until both `Space` objects are out of scope before checking the pool.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="cppreference" title="std::unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::unique_ptr::reset" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/reset.html" />
  <ReferenceItem :id="3" author="cppreference" title="std::unique_ptr::operator=" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/operator%3D.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Supervisor-Level ISA · satp and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
</ReferenceCard>
