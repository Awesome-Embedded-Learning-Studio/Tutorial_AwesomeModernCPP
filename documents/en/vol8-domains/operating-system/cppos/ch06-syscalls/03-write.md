---
title: "Limiting Each Write to 512 Bytes"
description: "We implement WriteConsole in the kernel and Write and Print on the user side so longer strings can reach the kernel in several calls."
chapter: 6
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
  source: documents/vol8-domains/operating-system/cppos/ch06-syscalls/03-write.md
  source_hash: 4a484baf34d552278eee98987910bd7e7fbb80b291a48da49293742be0d5060c
  translated_at: '2026-12-29T06:23:52+00:00'
  engine: anthropic
  token_count: 3281
---

# Limiting Each Write to 512 Bytes

[We just tried reading across a page boundary](./02-user-address.md). As long as both pages the user supplies are readable, `Space::read` copies all the requested bytes. But if the user wants to print ten thousand bytes of text, are we going to put a ten-thousand-byte array on the kernel stack too?

Open `kernel/memory/page_config.h` and do the arithmetic. The `0x10000` bytes `kKernelStack` gives us are just 65536 in decimal. Once we enter the output function, we can't help ourselves to the stack space occupied by all the functions that haven't returned yet. Let's reserve 512 bytes per write and ask the user program to split anything longer across several writes. How much stack space we reserve has nothing to do with how many bytes the serial port can print on a line.

## A Length Shared by the User Program and Kernel

Create `console_config.h` under `~/cppos-lab/mine/kernel/drivers`. We'll keep the length here on its own. When the user program needs that number, it can include just this header without pulling in declarations for the kernel's output functions.

```cpp
#pragma once

#include <stddef.h>

namespace console {
inline constexpr size_t kConsoleChunk = 512;
}
```

Create `output.hpp` in the same directory. We take a block of user data with an explicit length. Even if there's a zero byte in the middle, the bytes after it still count. The kernel needs to know which address space the user address belongs to, so we pass in a `Space` too.

```cpp
#pragma once

#include "kernel/memory/space.hpp"

long WriteConsole(const Space& space, uintptr_t address, size_t size);
```

Next create `kernel/drivers/output.cpp`. When you get to the `if`, pause for a moment. Could we swap the two conditions?

```cpp
#include "kernel/drivers/output.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/drivers/console.hpp"
#include "kernel/drivers/console_config.h"
#include "kernel/memory/space.hpp"

long WriteConsole(const Space& space, uintptr_t address, size_t size) {
    char text[console::kConsoleChunk];
    if (size > sizeof(text) || !space.read(text, address, size)) {
        return -1;
    }
    for (size_t i = 0; i < size; ++i) {
        Put(text[i]);
    }
    return static_cast<long>(size);
}
```

Suppose all 513 bytes we're given are readable. Does `space.read` know how big the receiving array `text` is? Put `space.read` on the left and by the time we compare lengths after the copy, we've already written one byte past the array.

We're using the built-in C++23 `||`. As soon as the condition on the left is true, the whole expression's value is determined. We don't even evaluate the expression on the right. That's what we mean by short-circuit evaluation. Put the size check on the left and an oversized request never even reaches `read`. <RefLink :id="1" preview="Evaluation order of the built-in logical OR operator" />

Now look at `Put` below. We wait for all the data to arrive before printing anything. If reading the second page fails, we won't print even the first byte of this request. Replacing it with the kernel's `Print(text)` would get us into trouble too. When we fill all 512 bytes, we haven't left an extra slot at the end for `\0`.

Look at `Put` in `kernel/drivers/console.cpp`. Each time it passes just one byte to `rv64::Firmware`. If the user program writes all 16 bytes of `"hello from user\n"` in one call, the kernel has to call the legacy SBI printing service 16 times. `Put` doesn't pass back the firmware's return value, so the 16 we return here only means we completed 16 calls to `Put`. We haven't confirmed byte by byte what reached the terminal. <RefLink :id="2" preview="The legacy console call accepts one character at a time" />

## Writing Another Print for the User Program

Replace all of `user/runtime/runtime.hpp` with the following. `Main` and `Exit` from last time are still here. We'll use `Write` for data with a known length and `Print` for the strings we usually want to print.

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

int Main(const char* args);
long Write(const char* data, size_t size);
[[noreturn]] void Exit(int code);
long WriteAddress(uintptr_t address, size_t size);
void Print(const char* text);
```

Why add `WriteAddress` too? We want to see whether the kernel can reject a two-byte request starting at `0x7fffff`. We can pass an integer directly without creating an unusable pointer in the user program, let alone reading what it points to.

Replace `user/runtime/runtime.cpp` with the next two blocks. The first goes through the original `Exit`. We use `reinterpret_cast` to turn the pointer in the user program into an integer we can pass on this target. The bytes it points to stay right where they are.

```cpp
#include "user/runtime/runtime.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/drivers/console_config.h"

long WriteAddress(uintptr_t address, size_t size) {
    return rv64::Invoke(Call::kWrite, address, size);
}

long Write(const char* data, size_t size) {
    return WriteAddress(reinterpret_cast<uintptr_t>(data), size);
}

[[noreturn]] void Exit(int code) {
    for (;;) {
        rv64::Invoke(Call::kExit, code);
    }
}
```

That's all there is to `Write`. Even if you pass a length of 513, it makes just one request for the kernel to write 513 bytes. The kernel function we just wrote will naturally return -1. Do we have to count the length ourselves every time we print a string? Let's add a `Print` at the end of the file to do that job.

```cpp
void Print(const char* text) {
    while (*text != '\0') {
        size_t size = 0;
        while (size < console::kConsoleChunk && text[size] != '\0') {
            ++size;
        }
        const long kWritten = Write(text, size);
        if (kWritten <= 0) {
            return;
        }
        text += kWritten;
    }
}
```

Walk through a string of 512 `x` characters followed by a newline. The inner loop stops once `size` reaches 512. The left side of `&&` is already false, so we don't even read `text[512]` this time. When the kernel returns 512, we advance `text` by that many bytes. Only then does the outer loop see the newline we just skipped. The second `Write` has a length of 1. When it returns we advance one more byte, and only now do we read the terminating zero.

If the kernel returns zero and we try again with the same address, we might never get out of the loop. We certainly can't advance the pointer by a negative result either. So `Print` returns immediately on a nonpositive result. If you need to know whether everything was written, use `Write` directly. It returns a `long`.

::: warning Give Print a string that's readable all the way to the terminator
The user program itself has to read `*text` to decide how many bytes to write. Try `Print` with an array that has no terminating zero and we might read beyond the array before the kernel even gets a request. The kernel's address checks can't cover those reads. When you know the exact length of the data, use `Write`.
:::

## Will the Same Function Name Cause a Multiple Definition Error

Open `cmake/rv64.cmake`. This time we're looking for `add_executable(${kernel} ...)`, which creates the kernel target. Find `console.cpp` in its source list and add the new `output.cpp` on the next line:

```cmake
        kernel/drivers/console.cpp
        kernel/drivers/output.cpp
```

We haven't touched the list of user programs above it yet. Keep `user/diagnostics/probe.cpp` there.

Let's build in Bash and take a look at the symbols in the two files before linking. Notice which target's directory each `llvm-nm` command points to.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-06 -G Ninja
cmake --build build-06 --target kernel
llvm-nm -C build-06/CMakeFiles/kernel_runtime.dir/user/runtime/runtime.cpp.o | grep ' T Print'
llvm-nm -C build-06/CMakeFiles/kernel.dir/kernel/drivers/console.cpp.o | grep ' T Print'
```

```text
0000000000000000 T Print(char const*)
0000000000000000 T Print(char const*)
```

Sure enough, both object files define `Print`. We link `kernel_runtime` into the user program, while the other file, `console.cpp.o`, goes straight into the kernel link. Remember `.incbin` from Station 5? The kernel gets the contents of an already linked user ELF file. The linker won't treat the `Print` inside it as another kernel function to link.

If you get a multiple definition error in the kernel, check whether you added `user/runtime/runtime.cpp` to the kernel source list too. On the other hand, don't be surprised if you can't find `WriteConsole` in `kernel.elf` itself yet. We haven't called it, and the link option `--gc-sections` lets the linker drop unused function sections.

## Checking for an Extra Output Byte Without Booting a Virtual Machine

Before the kernel actually uses `WriteConsole`, let's see exactly what it passes to `Put`. Letters are easy enough, but if there's a zero byte in the middle, how could we count accurately just by looking at the letters on screen? Fortunately, there's not a single assembly instruction in the `output.cpp` we just wrote. It finds user data with the `Space` we've already run on the host, and it only calls `Put` to hand data to the device. Could we write a separate `Put` for the host experiment that records one byte per call?

Create `output-test.cpp` in `~/cppos-lab/lab/ch06`. We'll implement `Put` ourselves this time, so include only the kernel header that declares it. Don't compile `console.cpp`, which calls the firmware. Pause at the closing brace of `Put`:

```cpp
#include <cstdio>

#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
#include "test/check.hpp"

namespace {
size_t count = 0;
}

void Put(char byte) {
    ++count;
    if (count <= 3) {
        std::printf(" %02x", static_cast<unsigned>(static_cast<unsigned char>(byte)));
    }
}
```

We'll print the first three bytes we receive in hexadecimal and just count the rest. The 2 in `%02x` means at least two digits, padded on the left with zeros as needed. If the user really sends a zero byte, you'll see a clear `00`. We convert `byte` to `unsigned char` and then to `unsigned` because we want the original numeric value of a byte and we need to pass the unsigned integer that `%x` expects.

Next add a function at the end of the file to reset the count before each experiment. We'll print the kernel's return value separately from the actual number of calls to `Put`. If the function says it wrote 3 bytes but only sent one, the numbers for `result` and `calls` won't match.

```cpp
void Try(const Space& space, uintptr_t address, size_t size) {
    count = 0;
    std::printf("size=%zu bytes:", size);
    const auto result = WriteConsole(space, address, size);
    std::printf(" result=%ld calls=%zu\n", result, count);
}

int main() {
    Space space;
    Check(space.create());
    const char data[] = {'A', '\0', 'B'};
    Check(space.map(0x1000, Access::kRead, data, sizeof(data)));
    Try(space, 0x1000, 3);
    Try(space, 0x1000, 512);
    Try(space, 0x1000, 513);
    Try(space, 0x1fff, 2);
    Try(space, 0x1000, 0);
}
```

Having just seen that `data` is only three bytes long, does that `512` further down look a bit alarming? We didn't give `WriteConsole` a pointer to `data`. `Space::map` has already copied the three bytes of the source array to the start of a new page. The rest is memory the page pool gave us too. Reading 512 bytes from the start of the page, or even one more for a total of 513, stays within that page. So we can test excessive length separately from an invalid address.

Go back to the project directory and compile with the host Clang as before. Compared with the command we used to compile `address.cpp` last time, we've added our new `kernel/drivers/output.cpp`.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -O1 -fsanitize=address,undefined \
    ~/cppos-lab/lab/ch06/output-test.cpp kernel/drivers/output.cpp \
    kernel/memory/pages.cpp kernel/memory/space.cpp test/poison.cpp \
    -o ~/cppos-lab/lab/ch06/output-test
~/cppos-lab/lab/ch06/output-test
```

```text
size=3 bytes: 41 00 42 result=3 calls=3
size=512 bytes: 41 00 42 result=512 calls=512
size=513 bytes: result=-1 calls=0
size=2 bytes: result=-1 calls=0
size=0 bytes: result=0 calls=0
```

Look at the first line. We read `0x41`, then `0x00`, and even `0x42` after that. If `WriteConsole` called the kernel's `Print`, which stops on zero, we'd only see 1 for `calls`. We index through the data up to `size`, so we pass on the zero just like any other byte.

On the second line we fill the array exactly, and `calls` reaches 512. If you already get -1 on the second line, check the greater-than sign in `size > sizeof(text)`. Don't turn it into greater than or equal to. The third line asks for just one more byte, and we don't call `Put` even once. We haven't quietly cut it down to 512 either. To tell later whether a program succeeded in writing in batches, we need to know exactly what result each batch can get.

We've put the last two lines together deliberately. Ask for two bytes at `0x1fff` and the second falls on an unmapped page, so we get -1. Ask for zero bytes and the address is within range, with nothing to print, so we get zero. If you only look at `calls`, which is zero both times, you can't tell success from failure.

## What If the Kernel Only Accepts Part of a Write

The kernel we've written so far either sends a whole batch of bytes or returns an error. But look back at `text += kWritten` in `Print`. Why didn't we just write `text += size`? Let's take the user runtime alone to the host and give it an `EnvironmentCall` that accepts at most two bytes per call. We'll see what difference the two versions make.

Create `short.cpp` in the experiment directory. We're only simulating the ordinary function that `Invoke` calls. We won't execute a RISC-V `ecall` on your computer. To keep it separate from `boot/user.cpp`, we'll use lowercase `main` as the host program's entry point.

```cpp
#include <cstdio>

#include "kernel/device/rv64/cpu.hpp"
#include "user/runtime/runtime.hpp"

namespace rv64::detail {
extern "C" long EnvironmentCall(uintptr_t first, uintptr_t second, uintptr_t,
                                uintptr_t number) {
    if (number != static_cast<uintptr_t>(Call::kWrite)) {
        return -1;
    }
    const auto* text = reinterpret_cast<const char*>(first);
    const int n = second > 2 ? 2 : static_cast<int>(second);
    std::printf("asked=%zu got=%d text=%.*s\n", static_cast<size_t>(second), n, n, text);
    return n;
}
}

int main() {
    Print("abcde");
}
```

How come we can turn an integer straight back into a pointer here? This time we're in the same Linux program from start to finish. `Write` turned a pointer into an integer, and the ordinary function received an address this very program had just supplied. Don't take this approach back into the kernel. We deliberately made two page tables give us different letters in the last article to distinguish these two situations.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ~/cppos-lab/lab/ch06/short.cpp user/runtime/runtime.cpp \
    -o ~/cppos-lab/lab/ch06/short
~/cppos-lab/lab/ch06/short
```

```text
asked=5 got=2 text=ab
asked=3 got=2 text=cd
asked=1 got=1 text=e
```

The first time we requested five bytes and the other side accepted only two. If we advanced by the requested five positions, `text` would already be at the end of the string and we'd lose all of `cde`. Instead we advance by the two actually returned, so the first letter next time is `c`. How can the requester trust that the returned count never exceeds the requested one? That's up to us as kernel writers to honor our agreement.

You can also replace `return n;` in `short.cpp` with `return 0;`. We're deliberately making the simulated function say it didn't accept a single byte, so go by the return value. The printed `text=ab` only tells us what it saw. Compile and run again with the commands above. Do you still see a second request this time? Restore `return n;` when you're done.

## Why Both Sides Have to Check the Length

We've already limited `Print` to finding at most 512 bytes at a time. Do we still need `size > sizeof(text)` in the kernel? Remember how we got `probe` to make a write request in the first article. We didn't even have a declaration for `Print` then, but we could still pass a length directly to `Invoke`. If you changed that 16 to ten thousand, who in the user program could stop you? Only the person writing the kernel function knows how much the array on the kernel stack can actually hold. Splitting the data in the user program makes ordinary calls convenient. The kernel's check has to work for requests from every source.

Could we just give the kernel a pointer and let it split the data into batches? Then the user program wouldn't even have to count the length of a string. Think back to `A`, zero, and `B`. If we pass only a pointer, we have to agree on a byte that marks the end. That's fine for an ordinary greeting, but awkward for data that can contain zeros. Instead `Write` goes by the caller's byte count alone. When we want to write a string, the user runtime finds the end for us.

There's another difference you only see when you write a really long message. Suppose the first 512 bytes go out, but the next batch can't be read. Did this `Print` send the whole message? No. Can we take back the first 512 bytes? No again. When we say we finish reading before we start printing, we mean one call to `WriteConsole`. One `Print` can call `Write` several times. Remember writing letters to two pages in two calls last time? The second `write` failed, but the `X` from the first was still there.

When we say the next batch can't be read, who exactly can't read it? If the string you give `Print` has no accessible terminator, the user program itself may fail while counting the length. The kernel never even gets the next request. To test the kernel's ability to reject a bad address in isolation, we'll still use `WriteAddress` to pass the integer address directly.

In our host experiment, `return n` was an ordinary function return. Back on RISC-V with `ecall`, we'll have to find a way to [resume the user program waiting for the result](./04-resume.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="ISO C++ Working Group" title="C++ working draft: Logical OR operator" url="https://eel.is/c++draft/expr.log.or" />
  <ReferenceItem :id="2" author="RISC-V International" title="SBI v3.0: Console Putchar" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
</ReferenceCard>
