---
title: "Letting the Kernel Count: free pages: 256"
description: "We borrow and return a page twice in the RV64 kernel, check the serial output, then look in the symbol table and disassembly for the memory the pool occupies and the loop that zeros a reallocated page."
chapter: 2
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch02-frames/07-boot-pages.md
  source_hash: 1d9f2cfeb6b0f471b4988fc1e65658c62978266751aeb983205bac384b4d7559
  translated_at: '2026-12-29T06:23:00+00:00'
  engine: anthropic
  token_count: 1965
---

# Letting the Kernel Count: free pages: 256

[Last time we borrowed all 256 pages at once on Linux](./06-host-tests.md). This time we’ll just have the kernel write a 1 to one page. Once we return the page and borrow it again, will that 1 still be there? Besides checking the page count on the serial console, let’s look inside the kernel file and find out where we put the page pool.

But [the `Print` we wrote for the kernel in Station 1](../ch01-boot/04-console.md) can only print strings. Sure, you could write `Print("256");`, but then it would print 256 even if we forgot to return a page!

## Printing an integer with Put

Go back to your own project and open the console header from Station 1. Add `#include <stdint.h>` below `#pragma once` and a declaration for `Decimal` after `Print`. Here’s the updated `kernel/drivers/console.hpp`:

```bash
cd ~/cppos-lab/mine
```

```cpp
#pragma once

#include <stdint.h>

void Put(char byte);
void Print(const char* text);
void Decimal(uint64_t number);
void Require(bool condition, const char* message);
[[noreturn]] void Shutdown();
```

Divide 256 by 10 and you get a remainder of 6. We can use `'0' + 6` to get the character code for `'6'`. But print each remainder as soon as we get it and you’ll see 652. We want to save the 6 for last, so let’s wait for the same function to finish printing 25 before calling `Put`.

Open `kernel/drivers/console.cpp` and add `#include <stdint.h>` below the first line that includes `console.hpp`. Put the following function between the definitions of `Print` and `Require`.

```cpp
void Decimal(uint64_t number) {
    if (number >= 10) {
        Decimal(number / 10);
    }
    Put(static_cast<char>('0' + (number % 10)));
}
```

Before `Decimal(256)` can print the 6, it calls `Decimal(25)`, and `Decimal(25)` in turn calls `Decimal(2)`. At 2 we skip the `if` and print the character `2` straight away. When we get back to the call handling 25, we can finally print the 5 we saved, and one more return brings us to `6`. Try substituting 0 too. Since we put `Put` outside the `if`, we still print a `0`.

## Why we need two pairs of braces

Open `boot/kernel.cpp`. We already wrote `OwnedPage` in the top half in the fifth article. Keep the includes and the unnamed namespace at the top, and replace just the original `KernelMain` in its entirety with the following function.

```cpp
extern "C" void KernelMain() {
    auto& pool = Pages::self();
    {
        OwnedPage page(pool.take());
        Require(page != nullptr, "allocation");
        page->words.front() = 1;
    }
    {
        OwnedPage reused(pool.take());
        Require(reused != nullptr && reused->words.front() == 0, "stale bytes");
    }
    Require(pool.available() == memory::kPageCount, "leaked frame");
    Print("reused frame: zeroed\nfree pages: ");
    Decimal(pool.available());
    Print("\n");
    Shutdown();
}
```

Cover everything from the second pair of braces down with your hand. The first time we borrow page 0, we check that we actually got it before writing 1. As we step past the closing brace, the destructor of `page` calls the deleter to return page 0 to `pool`. Now take your hand away. Our second call to `take` starts looking at 0 again. Nobody has borrowed page 0 since we returned it, so we’ll get it back.

This time we’ve joined two checks with `&&`. If the second allocation fails, `reused != nullptr` on the left is false and the expression on the right won’t be evaluated. No need to worry about the program trying to get to `words` through a null pointer. We wait until we’re past the second pair of braces and `reused` has returned its page too before asking `available()`. <RefLink :id="1" preview="Short-circuit evaluation of the built-in logical AND operator in C++23." />

::: warning When you see a zero, check which page you got
If you merge the two pairs of braces into one, `page` still holds page 0, so our second allocation gets page 1. Even if you forgot the zeroing code, we could read the zero written to page 1 at boot. Once both objects have returned their pages normally, the output might still look exactly right. For now we’re relying on `take` always looking for a free page from the beginning, so keep [our earlier experiment that explicitly compares the two addresses](./04-reuse.md) too.
:::

## A run in QEMU

We’ll use the `build-02` directory we created in the previous article.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-02 -G Ninja
cmake --build build-02 --target run
```

After the OpenSBI startup messages, we saw these two lines at the end of the serial output, then we were back at the prompt.

```text
reused frame: zeroed
free pages: 256
```

If you still see `cppos: supervisor online`, check that you edited `mine/boot/kernel.cpp` and that you’re really running the build from `build-02`. If the serial console prints `panic: stale bytes`, we need a closer look at the second `Require`. Did we fail to get a page at all, or did we get one and read a nonzero value? Temporarily replace that one statement with the following two and rerun `cmake --build build-02 --target run`.

```cpp
Require(reused != nullptr, "second allocation");
Require(reused->words.front() == 0, "stale bytes");
```

If you see `second allocation`, check how `take` looks for a free page. If you still see `stale bytes`, open `kernel/memory/pages.cpp` and check that `page.words.fill(0);` comes before `return &page;` in `Pages::take()`. Once you’ve checked, switch the two statements back to the original one. If the serial console reports `panic: leaked frame`, find the second closing brace and see whether `reused` is still in scope when we check the page count.

## Teaching the script from Station 1 to recognize both lines

If we ran the log check from Station 1 now, the script would still be looking for `cppos: supervisor online`. Open `test/boot.cmake` and replace just the `set(expected ...)` lines near the top with the following. Keep the first line, `cmake_minimum_required`, and all the checks starting at `math(EXPR limit ...)` further down.

```cmake
set(expected
    "reused frame: zeroed"
    "free pages: 256")
```

Once the script finds the first message, we have it look for the second in the remaining output. If `panic:` shows up in the log, the script will mark the boot as failed even if it finds both messages. Now let’s include the Linux page pool test and see how all three checks turn out.

```bash
cd ~/cppos-lab/mine
cmake --build build-02 --target check
```

Here’s an excerpt from our CTest output this time:

```text
    Start 1: host.pages
1/3 Test #1: host.pages .......................   Passed    0.01 sec
    Start 2: rv64.kernel
2/3 Test #2: rv64.kernel ......................   Passed    0.05 sec
    Start 3: rv64.kernel_ubsan
3/3 Test #3: rv64.kernel_ubsan ................   Passed    0.05 sec

100% tests passed out of 3
```

The last two tests booted the plain kernel and the kernel with undefined behavior checks, respectively. If the latter detects a problem, it executes the trap instruction we discussed in Station 1 to interrupt normal execution. You won’t see a Linux ASan report. To see what each image printed separately, use `tail` to list the last two lines of each serial log.

```bash
tail -n 2 build-02/kernel.elf.serial.log build-02/kernel_ubsan.elf.serial.log
```

## Where the extra page came from

In the third article we defined `g_pages` inside a function and said it wouldn’t take up any of our 64 KiB kernel stack. Now that we have the ELF file, it’s time to find that variable. Run the following command in `mine`. With `-C`, the tool demangles C++ names into a readable form. Add `-S` for another column showing symbol sizes. <RefLink :id="2" preview="Options in llvm-nm for symbol sizes, sorting, and displaying C++ names." />

```bash
llvm-nm -nSC build-02/kernel.elf
```

Scroll to the bottom. Here’s what we saw:

```text
0000000080400000 0000000000101000 b Pages::self()::g_pages
0000000080400000 0000000000000000 B bss_begin
0000000080400000 0000000000000000 A kKernelData
0000000080501000 0000000000000000 B bss_end
0000000080511000 0000000000000000 B stack_top
```

Notice that `g_pages` starts at `0x80400000`, exactly the same address as `bss_begin`. Its size is `0x101000`. But we already worked out that 256 pages times `0x1000` gives us `0x100000`. Where did that whole extra `0x1000` come from?

Look back at the definition of `Pages`. After the page array we also put a row of `bool` flags and a `size_t`. In this RV64 kernel build, the 256 flags take up `0x100` bytes and the count takes another 8. Because `Pages` contains `Page` objects aligned to 4096 bytes, its total size also has to keep the next object of the same type aligned. Round up from `0x100108` and we get `0x101000`. That extra space holds the bookkeeping members and padding. Don’t go lending it out too!

Subtract `bss_end` from `stack_top` and we still get `0x10000`. The stack is still 64 KiB. It’s `.bss` that grew. Remember [the zeroing loop from Station 1](../ch01-boot/03-boot-asm.md)? This time it has its work cut out for it before we enter `KernelMain`. But the boot loop runs only once. Who writes the zeros the second time we borrow a page?

## Looking for sd again inside take

Use the following command to inspect the disassembly. Once `less` shows the first screenful, type `/Pages::take()` and press Enter to search. Press `q` to get back to the shell prompt.

```bash
llvm-objdump -dC build-02/kernel.elf | less
```

We saw these lines after the call to `SetAccessible`. If you’re using a different compiler version, both the instruction addresses and the registers may differ.

```text
8020009c: 8522         	mv	a0, s0
8020009e: 6585         	lui	a1, 0x1
802000a0: 95a2         	add	a1, a1, s0
802000a2: 0004b023     	sd	zero, 0x0(s1)
802000a6: 04a1         	addi	s1, s1, 0x8
802000a8: feb49de3     	bne	s1, a1, 0x802000a2 <Pages::take()+0x5e>
```

Here `s0` holds the starting address of the page we just found. We use `lui` to put a 1 twelve bits up, giving us `0x1000`. Add the page’s starting address and `a1` holds the first address past the end of the page.

There’s `sd zero` again. Initially `s1` points to the start of the page. After we write 8 bytes, `addi` moves it forward by the same amount. As long as the values in registers `s1` and `a1` differ, `bne` sends us back to `0x802000a2` to keep writing. By the time we’ve covered `0x1000` bytes, we’ve written `4096 ÷ 8 = 512` numbers.

So this time we didn’t find a call to `memset` in `take`. We supplied the function in the fourth article, but Clang 23.1.7 generated a loop directly in this `-O2` build. If you see a function call with a different version, follow the call to its implementation.

We can now get a page from the kernel with room for exactly 512 64-bit integers. [At the next station, we’ll use one of those pages for a page table](../ch03-sv39/index.md) and see how the processor knows which of those 512 entries to look at when it gets an address.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
  <ReferenceItem :id="2" author="LLVM" title="llvm-nm: list LLVM bitcode and object file symbol table" url="https://llvm.org/docs/CommandGuide/llvm-nm.html" />
</ReferenceCard>
