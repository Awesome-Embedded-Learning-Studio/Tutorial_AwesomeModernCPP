---
title: "Software Page Walks for `read` and `write`: Copying One Page at a Time"
description: "We check an entire user buffer before using span to copy one page at a time, put the second page elsewhere, and check whether a failed write changes the first byte."
chapter: 3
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
  source: documents/vol8-domains/operating-system/cppos/ch03-sv39/04-copy.md
  source_hash: 411929cf280a41597384b5e8e2ccfcf3e78a01d68dfc1f2c838db3ca4fd5bcfe
  translated_at: '2026-12-29T06:12:21+00:00'
  engine: anthropic
  token_count: 1935
---

# Software Page Walks for `read` and `write`: Copying One Page at a Time

Let’s pick up [the example at the end of the last article](./03-map.md). We want to write `"x"` starting at `0x10fff`, two bytes including the terminating zero. The spot for `x` is writable, but where does the terminating zero go? Right at `0x11000`, the start of a read-only page.

If we write to each page as soon as we look it up, by the time we find out the second page isn’t writable, we’ve already written `x`. Even if `write` returns `false`, can you still read the original byte at `0x10fff`? When a write fails for lack of permission, we want it to leave even the first byte untouched. That’ll cost us another walk through the page tables.

## On the first pass we just ask whether we can write

Open `kernel/memory/space.cpp`. All the functions we write today go after `map`. We’ll handle both read and write checks in `check`. The `writing` parameter tells us whether we’re going to modify the contents of a user page this time.

```bash
cd ~/cppos-lab/mine
```

```cpp
bool Space::check(uintptr_t address, size_t size, bool writing) const {
    if (address >= memory::kUserTop || size > memory::kUserTop - address) {
        return false;
    }
    const auto kNeed = kValid | kRead | kUser | (writing ? kWrite : 0U);
    for (uintptr_t cursor = address; cursor < address + size;
         cursor += memory::kPageSize - (cursor % memory::kPageSize)) {
        const auto* entry = walk(cursor, false);
        if (!entry || (*entry & kNeed) != kNeed) {
            return false;
        }
    }
    return true;
}
```

If you just write `address + size > memory::kUserTop`, let’s give it `0x10000` and the largest length `size_t` can represent, `SIZE_MAX`. In our 64-bit environment the unsigned sum wraps around to `0xffff`, which is actually smaller than the start address. Even the loop condition `cursor < address + size` is false. We can get to `return true` without checking a single page. <RefLink :id="1" preview="Unsigned integer arithmetic in C++ is modular, with the modulus determined by the type’s width." />

So we’ve turned the question around. How many bytes can we still fit between the starting address you gave us and the upper bound of the user region? Once we’ve confirmed that the start is below `kUserTop`, we can safely subtract. You won’t see that addition in the loop unless the requested length fits in the remaining space.

Now take `cursor = 0x10fff`. We have `4096 - 4095` bytes left on this page. Adding just 1 takes us to `0x11000`, still short of the loop’s endpoint at `0x11001`, so we have to check again. If you added 4096 each time, we’d be at `0x11fff` on the second pass. We wouldn’t even enter the loop again, and we’d miss the permissions on the second page.

We’re checking an address supplied by a user program here. The kernel data segment is readable and writable too, but we can’t let the user program treat it as its own buffer. `walk` limits the range of user addresses, and the entry we find must also have `U` set. For a write, `kNeed` is `0x17`. Add the valid bit `0x01`, read permission `0x02`, the user bit `0x10`, and write permission `0x04` and you’ll see why.

Why not just compare `*entry == kNeed`? Remember, we put the physical page number in the entry too. `*entry & kNeed` keeps only the bits we want to check. If any one is missing, the result won’t equal `kNeed`. To read the same page, we simply drop the requirement for write permission.

If you pass a length of 0 and a starting address below `kUserTop`, `check` skips the loop and goes straight to `true`. So we can’t use a zero-length read to tell whether an address is mapped. To find out whether you can read a page, try reading at least one byte.

## Where to start copying on the second pass

Look at the two addresses in `read`. `source` is an integer address as seen by the user program. `dest` is a pointer to a buffer we’ve prepared in the kernel or the Linux test program. Which one can we pass straight to `CopyBytes`?

```cpp
bool Space::read(void* dest, uintptr_t source, size_t size) const {
    if ((!dest && size != 0) || !check(source, size, false)) {
        return false;
    }
    std::span output(static_cast<unsigned char*>(dest), size);
    while (!output.empty()) {
        const auto* page = frame(*walk(source, false));
        const auto kBytes =
            std::as_bytes(std::span(page->words)).subspan(source % memory::kPageSize);
        const size_t kCount = std::min(output.size(), kBytes.size());
        CopyBytes(output.data(), kBytes.data(), kCount);
        output = output.subspan(kCount);
        source += kCount;
    }
    return true;
}
```

We can use `dest` directly, but we have to pass `source` to our `walk`. Dereference the returned pointer to get the entry, then use `frame` to find the `Page` in the pool. That gets us to the start of the page. We’re still a page offset away from the byte we want to read.

The elements of `page->words` are 64-bit integers. If you used an offset of 4095 in `subspan` there, you’d skip 4095 integers. There are only 512 on the whole page! So we use `std::as_bytes` to view them as 4096 consecutive bytes, then `subspan` to skip the first 4095 bytes. That leaves exactly one byte at the end of the page. <RefLink :id="3" preview="as_bytes and as_writable_bytes return views that provide bytewise access." />

The `std::span` we’re using in C++23 has been around since C++20. It lets us describe a buffer as a contiguous sequence of elements with a length. `output = output.subspan(kCount)` just moves the range we’ll fill next forward. The bytes we’ve already filled stay right where they are. <RefLink :id="2" preview="Subranges of a span and functions for viewing object representations as bytes." />

If you read six bytes starting at the second-to-last byte of a page, `output.size()` gives us 6 on the first pass and `kBytes.size()` gives us 2, so we take just 2. What changes next is the virtual address `source`. Don’t keep reading past the `Page` we just used. We have to look up the new `source` to find out where the contents of the next page are. Starting at the beginning of that page we have 4096 bytes available, but `output` has only 4 slots left, so 4 is all we need this time.

Now reverse the direction to write `write`. This time the user address is in `dest`, and we want to modify the page contents, so we use `as_writable_bytes`. Remember to change the last argument to `check` too.

```cpp
bool Space::write(uintptr_t dest, const void* source, size_t size) const {
    if ((!source && size != 0) || !check(dest, size, true)) {
        return false;
    }
    std::span input(static_cast<const unsigned char*>(source), size);
    while (!input.empty()) {
        auto* page = frame(*walk(dest, false));
        const auto kBytes =
            std::as_writable_bytes(std::span(page->words)).subspan(dest % memory::kPageSize);
        const size_t kCount = std::min(input.size(), kBytes.size());
        CopyBytes(kBytes.data(), input.data(), kCount);
        input = input.subspan(kCount);
        dest += kCount;
    }
    return true;
}
```

::: warning Why we can dereference the result of the second walk directly
From the start of `check` to the end of the copy, we have no other code removing mappings or changing permissions. If you allow concurrent unmapping, you’ll need to ensure that the pages you find stay valid throughout the copy. We’ve also checked only the user address side. The caller must make sure the ordinary pointer on the other side has enough space behind it and doesn’t overlap the user pages.
:::

## When all we know is a string’s maximum length

Suppose you want to read a string at `0x10ffe`. The page ends with `'a'` and a zero, and we haven’t mapped the next page. Your array can hold 32 characters, but if you ask `read` to fill it in one go, it won’t find a mapping for the next page and will return `false`. We should have stopped at the second byte! Here we’d rather do a few more page walks and have `read` fetch just one byte at a time so we can check for a terminating zero.

```cpp
bool Space::string(char* dest, uintptr_t source, size_t capacity) const {
    for (size_t i = 0; i < capacity; ++i) {
        if (!read(dest + i, source + i, 1)) {
            return false;
        }
        if (dest[i] == '\0') {
            return true;
        }
    }
    return false;
}
```

Notice that `string` doesn’t give you the same guarantee as a single `read`. If we exhaust the capacity without finding a zero, `string` returns `false`, but the bytes we’ve already read are in `dest`. So give it a valid array that’s large enough, and wait for it to return `true` before passing the array to `Print` as a string.

## Adjacent virtual addresses with a physical page in between

If two adjacent virtual pages happen to be adjacent in the pool too, copying six bytes in one go might still give us the right result. Create `copy.cpp` in `~/cppos-lab/lab/` and write the experiment below. We’ll slip a page holding `!` between the two data pages and see whether a cross-page write changes it.

You might wonder why we start mapping at `0x12000`. Remember the order in which our first `map` borrows pages? After the data page, we still need a middle table and a bottom-level table. If we started at `0x10000`, its immediate neighbor would be the middle table. Letting the read-only `0x12000` get the tables built first means each of the next three calls to `map` needs just one page.

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <cstring>

int main() {
    Space space;
    Check(space.create());
    Check(space.map(0x12000, Access::kRead));
    Check(space.map(0x10000, Access::kWrite));
    Check(space.map(0x13000, Access::kRead, "!", 2));
    Check(space.map(0x11000, Access::kWrite));
    char text[6]{};
    Check(space.write(0x10ffe, "abcde", 6));
    Check(space.read(text, 0x10ffe, 6));
    Check(std::strcmp(text, "abcde") == 0);
    Check(space.read(text, 0x13000, 1) && text[0] == '!');
    Check(space.read(text, 0x11000, 4) && std::memcmp(text, "cde", 4) == 0);
    Check(space.write(0x11fff, "Q", 1));
    Check(!space.write(0x11fff, "x", 2));
    Check(space.read(text, 0x11fff, 1) && text[0] == 'Q');
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/copy.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/copy && ../lab/copy && echo OK
```

We got `OK` here. Our pool always looks for a free slot from the beginning, so count forward from page 0, which holds the root table, and you’ll find `0x10000`, `0x13000`, and `0x11000` on pages 5, 6, and 7 respectively. If the `!` on page 6 disappears, check the length `write` passes to `CopyBytes` on each iteration.

We also deliberately read four bytes from `0x11000` separately and compared even the zero after `cde`. If both `read` and `write` forgot to switch pages at the boundary, reading back just the whole string might not reveal the mistake.

The read-only page in our opening example was at `0x11000`. We moved it to `0x12000` in the experiment, so this time we need to protect the `Q` at `0x11fff`. If you can’t read `Q` back, see whether `check` examined the permissions at `0x12000` before the copy.

If we change even the root table, can you still read back the six bytes we just wrote? [Next time we’ll put two trees side by side](./05-two-spaces.md) and add the cross-page reads and writes we just practiced back into the CMake tests.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="cppreference" title="Fundamental types · Unsigned integers" url="https://en.cppreference.com/w/cpp/language/types.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::span" url="https://en.cppreference.com/w/cpp/container/span.html" />
  <ReferenceItem :id="3" author="cppreference" title="std::as_bytes, std::as_writable_bytes" url="https://en.cppreference.com/w/cpp/container/span/as_bytes.html" />
</ReferenceCard>
