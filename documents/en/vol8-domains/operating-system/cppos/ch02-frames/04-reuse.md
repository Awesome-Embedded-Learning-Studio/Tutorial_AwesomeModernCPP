---
title: "Zeroing a Returned Page Before Lending It Out Again"
description: "We fill a page with 99s, return it, borrow the same address again, and count the old values that remain, then supply the byte manipulation functions for RV64."
chapter: 2
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch02-frames/04-reuse.md
  source_hash: 599faf6819d895e4a9e7d39b6f07cd5342e09f609f6926f15dba82a01f73d22b
  translated_at: '2026-12-29T06:05:48+00:00'
  engine: anthropic
  token_count: 1846
---

# Zeroing a Returned Page Before Lending It Out Again

[Last time we returned two pages](./03-pool.md) and `available()` reported 256 again. Suppose we’d stored a line of text we’d just read from the console there. If you borrowed a page right afterward, could you read that line back?

We already have a page pool we can experiment with, so let’s run it once just as it is. Go back to the terminal and write another little program in `lab`.

```bash
cd ~/cppos-lab/mine
```

## How to tell whether we got the same page back

We want to fill the entire page with 99s. While we still have the page, we’ll record its address as an integer. Once the second allocation succeeds, we can compare the new address with it. That way every number you read in the loop below comes from the newly acquired pointer `next`.

```cpp
#include "kernel/memory/pages.hpp"
#include <cstdio>

int main() {
    auto& pool = Pages::self();
    auto* page = pool.take();
    if (!page) return 1;
    page->words.fill(99);
    auto old = reinterpret_cast<uintptr_t>(page);
    if (!pool.release(page)) return 2;
    auto* next = pool.take();
    if (!next) return 3;
    size_t dirty = 0;
    for (auto word : next->words) {
        if (word != 0) ++dirty;
    }
    std::printf("same: %d, dirty: %zu\n", reinterpret_cast<uintptr_t>(next) == old, dirty);
    return pool.release(next) ? 0 : 4;
}
```

Look at `page->words.fill(99)`. We’re using C++23’s `std::array` here, and `fill` assigns the same value to **each element**. Each element occupies 8 bytes, so we’ve written 512 integers with the value 99. <RefLink :id="1" preview="array::fill assigns the specified value to every element in the container." />

We could just read `next->words.front()` to see whether the start of the page had been zeroed. Why write a loop? Think about what happens if we set only the first number to 0. Of course `front()` gives us 0, but the 99s at the end of the page are still sitting there. So we use `dirty` to count how many numbers on the whole page are nonzero. We don’t insist on 99 either. If our zeroing code accidentally writes some other value, that still counts as an element we didn’t clear properly.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/reuse.cpp kernel/memory/pages.cpp kernel/memory/page_access.cpp \
    -o ../lab/reuse
../lab/reuse
```

Here’s what we got with the `take` from last time:

```text
same: 1, dirty: 512
```

We wrote 512 numbers, and all 512 survived. Now look at `same: 1`. Our loop starts looking at index 0 every time, and page 0, the one we just returned, is once again the first free slot. So we really did read those numbers back from the same page. If you’ve changed the way we look for a free page and you see `same: 0`, you’ve tested a different page, even if `dirty` prints 0. Restore [the loop in our previous `take`](./03-pool.md) and run it again.

## But we did put braces on the array

Look back at `Page frames_[memory::kPageCount]{};` in `kernel/memory/pages.hpp`. When we initialized the page pool, all the numbers in the array really were zero. But do we run that initialization again when we return a page?

Here are the lines from last time’s function that run on a successful return. No need to type them again.

```cpp
SetAccessible(*owned, false);
used_[owned - frames_] = false;
--allocated_;
return true;
```

Our `SetAccessible` is still an empty function. Of the next two lines, one updates the `bool` alongside the page and the other updates the count. Read all the way down to `return true;`. Can you spot a single line that changes `words`?

Look at `used_[0]` and `frames_[0]` separately for a moment. The former went from `true` to `false`, meaning the last borrower can no longer use the page. But our page pool `g_pages` is still there, and so is its array element `frames_[0]`. We didn’t destroy this `Page` in `release`, and we don’t construct it again the next time `take` hands out its address. When would that original `{}` get a chance to zero it again?

You could certainly zero the page in `release` while it’s still writable and give the next borrower a page full of zeros. We’ve put the code in `take` because even if we add another way to replenish the pool with free pages later, they’ll still have to go through `take` before we hand them over. As long as we finish zeroing the page before then, you’ll get a page full of zeros from beginning to end.

::: warning When we zero a page affects how long the data stays in memory
However long it takes for someone to borrow the page again, those original 512 numbers remain in memory the entire time. If you need the contents erased as soon as the page comes back, waiting until the next allocation is clearly too late. We don’t have any hardware stopping someone with an old pointer yet. Later we’ll get our Linux tests to help us find code that still reads or writes a page after returning it.
:::

## Where to put the line that zeros the page

Open `kernel/memory/pages.cpp` and find `SetAccessible(page, true);` in `take`. Add `page.words.fill(0);` between it and `return &page;`. Here’s the updated `if`:

```cpp
if (!used_[i]) {
    auto& page = frames_[i];
    used_[i] = true;
    ++allocated_;
    SetAccessible(page, true);
    page.words.fill(0);
    return &page;
}
```

If you put `fill` before `SetAccessible`, the experiment will still run for now. But once we mark returned pages inaccessible on Linux, writing a zero is still a write! The first error the checker finds might well be in our own zeroing code.

We don’t need to change the test program. Compile it again. This time we’ll use `&&` so the program runs only if the compile succeeds.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/reuse.cpp kernel/memory/pages.cpp kernel/memory/page_access.cpp \
    -o ../lab/reuse && ../lab/reuse
```

We also tried writing just `page.words[0] = 0;` in a separate run. Sure enough, the output changed to `same: 1, dirty: 511`. Here’s what we got when we cleared the whole page with `fill(0)`:

```text
same: 1, dirty: 0
```

## What if Clang needs memset

Above, we linked with the compiler driver on Linux, where an ordinary program can use the system C library. Now think back to the question we left open [when setting up the bare-metal headers in the first article](./01-headers.md). The kernel’s link options still include `-nostdlib`. If Clang emits a call to `memset`, where are we going to find it?

We checked Clang’s documentation on freestanding environments. Even with `-ffreestanding`, we need to supply implementations of `memset`, `memcpy`, and `memmove`. Whether the `fill` we just wrote actually uses `memset` is something we’ll have to check in the generated instructions. Let’s write these little functions now and look for them once we’ve linked the kernel. <RefLink :id="2" preview="Clang’s documentation on byte manipulation functions required in a freestanding environment." />

```bash
cd ~/cppos-lab/mine
mkdir -p base
```

Put the following at the start of the file. We’re using a syntax Clang supports to give the same function a different name in assembly. We define `FillBytes` in C++, but the name the linker sees is `memset`. <RefLink :id="3" preview="How to specify an assembly symbol name on a function declaration." />

```cpp
#include <stddef.h>
#include <stdint.h>

extern "C" void* FillBytes(void* target, int value, size_t size) asm("memset");
extern "C" void* RuntimeCopy(void* target, const void* source, size_t size) asm("memcpy");
extern "C" void* RuntimeMove(void* target, const void* source, size_t size) asm("memmove");

void* FillBytes(void* target, int value, size_t size) {
    auto* bytes = static_cast<unsigned char*>(target);
    for (size_t i = 0; i < size; ++i) {
        bytes[i] = static_cast<unsigned char>(value);
    }
    return target;
}
```

Notice the type of `bytes`. Each time we increment the index by 1, we advance just one byte. We convert `value` to `unsigned char` and write that byte on every pass through the loop. When we fill with 0, eight zero bytes here give us a `uint64_t` with the value zero. Pass in 99, though, and all 8 bytes become `0x63`. That’s a far cry from what we got with `words.fill(99)`.

Next, add the copy operation in the same file. The source and destination regions we give `memcpy` shouldn’t overlap, so we can just work from front to back.

```cpp
void* RuntimeCopy(void* target, const void* source, size_t size) {
    auto* output = static_cast<unsigned char*>(target);
    const auto* input = static_cast<const unsigned char*>(source);
    for (size_t i = 0; i < size; ++i) {
        output[i] = input[i];
    }
    return target;
}
```

For `memmove`, though, we do have to allow for overlapping memory regions. Write `A B C D` on a piece of paper and try moving the first three letters one place to the right together. If you start by writing `A` over `B`, where are you going to read the original `B` from on the next step? So when the destination address comes later, we write backward from the end. <RefLink :id="4" preview="memmove allows the source and destination memory regions to overlap." />

```cpp
void* RuntimeMove(void* target, const void* source, size_t size) {
    auto* output = static_cast<unsigned char*>(target);
    const auto* input = static_cast<const unsigned char*>(source);
    if (reinterpret_cast<uintptr_t>(output) > reinterpret_cast<uintptr_t>(input)) {
        for (size_t i = size; i > 0; --i) {
            output[i - 1] = input[i - 1];
        }
    } else {
        for (size_t i = 0; i < size; ++i) {
            output[i] = input[i];
        }
    }
    return target;
}
```

Going backward, we start at `size` and access index `i - 1` each time. Try substituting `size = 0`. The very first `i > 0` test fails, so we won’t subtract 1 from an unsigned 0 and end up with a huge number. We compile `base/bytes.cpp` only for bare metal. Don’t add it to the compile command for our Linux experiment.

Now every page we borrow is clean. But look back at the end of `reuse.cpp`. If we return from the function before printing, will that last `release` ever get to run? [Next time we’ll put a local object in charge of returning the page](./05-owner.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="cppreference" title="std::array::fill" url="https://en.cppreference.com/w/cpp/container/array/fill.html" />
  <ReferenceItem :id="2" author="LLVM" title="Clang Compiler User’s Manual: Freestanding Builds" url="https://clang.llvm.org/docs/UsersManual.html#freestanding-builds" />
  <ReferenceItem :id="3" author="GCC" title="Controlling Names Used in Assembler Code" url="https://gcc.gnu.org/onlinedocs/gcc/Asm-Labels.html" />
  <ReferenceItem :id="4" author="cppreference" title="std::memmove" url="https://en.cppreference.com/w/cpp/string/byte/memmove.html" />
</ReferenceCard>
