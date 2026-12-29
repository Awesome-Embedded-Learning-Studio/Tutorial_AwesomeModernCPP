---
title: "Building a Page Pool with take and release"
description: "We manage 256 page frames with two arrays, look up pages in use by address, and try returning the same page twice on Linux."
chapter: 2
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
  source: documents/vol8-domains/operating-system/cppos/ch02-frames/03-pool.md
  source_hash: 087220d6efc756862664a338301106fbddf8de07d99b80ff84b3839b4aaf3b0d
  translated_at: '2026-12-29T06:23:00+00:00'
  engine: anthropic
  token_count: 1948
---

# Building a Page Pool with take and release

[Last time we laid out a page](./02-page.md), reserving all 4096 bytes for `words`. Now we’ll put 256 `Page` objects in an array called `frames_`. Suppose we want to borrow two pages. We get `frames_[0]` the first time, so we’d better not get element 0 again the second time. Otherwise, write a number to the second page and when you read the same spot on the first page, wouldn’t you wonder why it changed too?

We’ll give those 256 pages 256 `bool` flags to go with them. If `used_[0]` is `true`, for example, we know `frames_[0]` is already on loan and we should check `used_[1]` next. Put the array of pages, the array that tracks which ones are free, and the operations for borrowing and returning them together, and we have an object that manages a batch of pages. We’ll call it a page pool.

## Where to put that 1 MiB

Open the header we wrote last time and find the assertion that checks the page size, `static_assert(sizeof(Page) == memory::kPageSize);`. We’ll define `Pages` right after it and put the operations we want callers to use under `public`.

```bash
cd ~/cppos-lab/mine
```

```cpp
void SetAccessible(const Page& page, bool enabled);

class Pages {
public:
    static Pages& self();
    Pages() = default;
    Pages(const Pages&) = delete;
    Pages& operator=(const Pages&) = delete;
    [[nodiscard]] Page* take();
    [[nodiscard]] Page* resolve(uintptr_t address);
    [[nodiscard]] bool release(Page* page);
    [[nodiscard]] size_t available() const { return memory::kPageCount - allocated_; }

private:
    Page frames_[memory::kPageCount]{};
    bool used_[memory::kPageCount]{};
    size_t allocated_ = 0;
};
```

Look for the `{}` at the ends of `frames_` and `used_`. We start with zero-filled pages and all the corresponding flags set to `false`. We keep a separate count of pages on loan, so when you ask how many are left we can just subtract `allocated_` from the total. Why count the ones on loan? Notice that its initial value is also 0. We can put that zeroing loop we wrote in Station 1 to good use.

If you write `Pages pool;` inside `KernelMain`, `frames_` alone will take up 1 MiB. How much did we reserve for the kernel stack again? 64 KiB. Even putting just 16 pages on the stack would fill it with `16 × 4096` bytes. Where would the function get the stack space it needs for itself?

Save the header and open `kernel/memory/pages.cpp`. At the top we’ll write a function that returns a reference. From now on, everyone can get to the same page pool through `Pages::self()`.

```cpp
#include "kernel/memory/pages.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/memory/page_config.h"

Pages& Pages::self() {
    static constinit Pages g_pages;
    return g_pages;
}
```

`static` gives the function-local `g_pages` static storage duration, so it’s still there after we return from `self()`. We’re also using [the `constinit` we tried in Station 1](../ch01-boot/03-boot-asm.md) again to have the compiler enforce static initialization. As for where the linker puts it, let’s wait until we’ve built the kernel and look it up together in the symbol table. <RefLink :id="1" preview="In C++23, constinit requires static initialization but doesn’t make the object read-only afterward." />

We’re returning a `Pages&`, so use `auto& pool = Pages::self();` at the receiving end too. Forget the `&` and you’d be asking to copy the entire page pool. We’ve marked both the copy constructor and copy assignment operator `= delete` in the class so the compiler will catch that mistake. You can still create another `Pages` object, of course, because the default constructor is public. In the kernel, we’ll use only the `g_pages` that `self()` returns.

## Handing out a free page

Let’s add `take` at the end of `pages.cpp`. For now we’ll just lend out the page and leave its contents alone. In a moment we’ll want to see what’s left in a page that’s been returned.

```cpp
Page* Pages::take() {
    for (size_t i = 0; i < memory::kPageCount; ++i) {
        if (!used_[i]) {
            auto& page = frames_[i];
            used_[i] = true;
            ++allocated_;
            SetAccessible(page, true);
            return &page;
        }
    }
    return nullptr;
}
```

Follow the loop through two allocations. The first time, we find a free page as soon as `i` is 0. We set `used_[0]` to `true`, and the number of pages on loan goes from 0 to 1. Once you have the address of page 0, call `take` again. The loop starts `i` at 0 all over again, but this time `!used_[0]` is false. We don’t get into the `if` until index 1. Once all 256 pages are out, the loop never enters that `if` and we get a null pointer.

We deliberately added `[[nodiscard]]` to the declaration of `take`. If you just write `pool.take();` and it succeeds, the pool marks that page as on loan but you haven’t kept its address. This attribute gives the compiler a chance to remind us not to throw away the result. Returning a page can go wrong too, so we’ll also check the return value of `release` in a moment.

The extra `SetAccessible` in the middle is there for our Linux tests. We’ll mark a page accessible when we lend it out and inaccessible when it comes back. We aren’t using the checking tool yet. Save `pages.cpp`, then create `kernel/memory/page_access.cpp` and give the kernel an empty implementation. We’ve marked both parameters `[[maybe_unused]]` so the compiler knows we’re ignoring them on purpose.

```cpp
#include "kernel/memory/pages.hpp"

void SetAccessible([[maybe_unused]] const Page& page, [[maybe_unused]] bool enabled) {}
```

## Which addresses we can safely accept

If everyone returned only pages they’d just borrowed, we could subtract `frames_` from the pointer to get the array index. But there’s nothing stopping you from defining a separate `Page foreign{};` and passing `&foreign` to `release`. We can’t just evaluate `&foreign - frames_` without checking first. Those pointers don’t even point to elements of the same array. <RefLink :id="2" preview="The array membership requirement for subtracting two object pointers in C++23." />

Go back to `kernel/memory/pages.cpp` and add `resolve` after `take`. In our Linux and RV64 environments, we use `uintptr_t` to store the integer we get by converting a pointer, then work out the offset using byte addresses. At the next station we’ll also be reading a number out of a table. We can pass it straight to `resolve` to recover the corresponding `Page`.

```cpp
Page* Pages::resolve(uintptr_t address) {
    const auto kOffset = address - reinterpret_cast<uintptr_t>(frames_);
    if (kOffset >= sizeof(frames_) || kOffset % memory::kPageSize != 0) {
        return nullptr;
    }
    const size_t kIndex = kOffset / memory::kPageSize;
    return used_[kIndex] ? &frames_[kIndex] : nullptr;
}
```

Suppose the first page is at `0x80400000`. If you give us `0x80401000`, the difference is `0x1000`, exactly 4096 bytes. Divide by the page size and we get a quotient of 1 and a remainder of 0. That’s the start of the page at index 1. Now move another 8 bytes along and pass in `0x80401008`. The quotient hasn’t changed, but the remainder is now 8. If we accepted that page on the strength of the quotient alone, even the address of the second integer would work for returning a page.

What if the address is below the first page? We’re doing unsigned integer subtraction on both Linux and RV64. Take the address one byte before the first page and subtract the start address. The result is the largest value that unsigned type can represent, well outside our 1 MiB range. At the other end, the address just past the array gives us an offset of exactly `sizeof(frames_)`, hence the equals sign in the comparison. Whether we can do this byte arithmetic depends on how the platform represents addresses when it converts pointers to integers. C++23 doesn’t prescribe a single representation for all machines. <RefLink :id="3" preview="Which parts of reinterpret_cast between pointers and integers are implementation-defined." />

Only after those two checks do we read `used_`. If the page we’re looking for isn’t on loan, we return a null pointer even if the address matches. Now add the function for returning a page at the end of the file.

```cpp
bool Pages::release(Page* page) {
    const auto* owned = resolve(reinterpret_cast<uintptr_t>(page));
    if (!owned) {
        return false;
    }
    SetAccessible(*owned, false);
    used_[owned - frames_] = false;
    --allocated_;
    return true;
}
```

Now we can safely write `owned - frames_`. That’s because `owned` is a pointer `resolve` retrieved from `frames_` itself. We turn off access to the page, then update `used_` alongside it. We don’t have to write anything to the page we’ve just taken back.

## Returning the same page twice in a row

Let’s try it directly on Linux. That way we can test a few lines of C++ as soon as we’ve changed them, without waiting for QEMU to boot the kernel every time. Create `pool.cpp` in `../lab/` and write a tiny caller.

```cpp
#include "kernel/memory/pages.hpp"
#include <cstdio>

int main() {
    auto& pool = Pages::self();
    auto* first = pool.take();
    auto* second = pool.take();
    if (!first || !second || first == second) return 1;
    std::printf("taken: %zu\n", pool.available());
    auto base = reinterpret_cast<uintptr_t>(first);
    std::printf("start: %d, inside: %d\n", pool.resolve(base) == first,
                pool.resolve(base + 8) != nullptr);
    if (!pool.release(first)) return 2;
    std::printf("again: %d\n", pool.release(first));
    if (!pool.release(second)) return 3;
    std::printf("returned: %zu\n", pool.available());
}
```

This time we need to give Clang both implementations we just wrote. If the linker can’t find `SetAccessible`, check whether you left `page_access.cpp` off the end of the second line.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/pool.cpp kernel/memory/pages.cpp kernel/memory/page_access.cpp \
    -o ../lab/pool
../lab/pool
```

Here’s what we got. The first and last lines both print the number of free pages.

```text
taken: 254
start: 1, inside: 0
again: 0
returned: 256
```

Look at `again: 0` in the middle. The first return already set `used_[0]` to `false`. The second time, we didn’t even get past `resolve`, so we never reached `--allocated_`. Otherwise, wouldn’t we have an extra page on the last line? If the program drops you back at the prompt early, type `echo $?` right away. The values 1, 2, and 3 in `main` will tell you which line it stopped at.

::: warning What if someone borrows the page between the two returns
You return the first page and someone else borrows it right away. Now `used_[0]` is `true` again. With only the address to go on, we can’t tell which pointer is left over from last time. If you return the page through the old pointer, you’ll end up returning a page someone else is using. So once you return a page, don’t use the old pointer to read, write, or return it again. For now we also have to limit borrowing and returning to one caller at a time. If two callers enter `take` concurrently, one might read the very same `false` before the other has written back `true`.
:::

So far we’ve looked only at addresses and page counts. What if we fill the first page with 99s before returning it? What will you see when you borrow it next? [Next time, we’ll count how many 99s are still there](./04-reuse.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="cppreference" title="constinit specifier" url="https://en.cppreference.com/w/cpp/language/constinit.html" />
  <ReferenceItem :id="2" author="cppreference" title="Arithmetic operators: Pointer arithmetic" url="https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Pointer_arithmetic" />
  <ReferenceItem :id="3" author="cppreference" title="reinterpret_cast conversion" url="https://en.cppreference.com/w/cpp/language/reinterpret_cast.html" />
</ReferenceCard>
