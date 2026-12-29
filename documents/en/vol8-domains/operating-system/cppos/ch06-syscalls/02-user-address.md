---
title: "How the Kernel Checks Whether It Can Read a User Address"
description: "Starting with two bytes at a page boundary, we experiment with how Space::read checks user addresses, permissions across pages, and lengths."
chapter: 6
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
  source: documents/vol8-domains/operating-system/cppos/ch06-syscalls/02-user-address.md
  source_hash: 52213f0b0f47f750ad9e0a340e862d9c4b510f05d5be34c77be36cf30dcaacf7
  translated_at: '2026-12-29T06:10:34+00:00'
  engine: anthropic
  token_count: 3053
---

# How the Kernel Checks Whether It Can Read a User Address

Write `Write("hello", 2)` on paper and count two bytes to the right from the start of the string. Naturally, you get `he`. Now put the first byte of that string at the end of a page. Once the kernel finds `h`, will adding one to the address it has still get it `e`?

## What's Missing from the Address the Kernel Gets

What we read from [the system call arguments](./01-call-numbers.md) is a user virtual address. Open `kernel/device/rv64/trap.S` and see what `from_user` does immediately after saving `sepc`.

```asm
    csrr t0, sepc
    sd t0, CTX_PC(t6)
    csrw satp, zero
    sfence.vma
```

By the time `RunUser` returns to C++, we've written zero to `satp`. The processor no longer translates S-mode memory accesses through the user page table we just used. Cast that integer to a pointer and read from it now, and even if the user really has a page mapped at that virtual address, the processor won't find it for us. <RefLink :id="1" preview="satp selects the address translation mode, and Bare performs no translation" />

Fortunately, we haven't returned the page table to the page pool. Look at `run_image` in `boot/kernel.cpp`. The `Space space` we created is still there. Starting from the root page table it holds, we can let `Space::read` do the lookup itself, find the physical page for the user page, and copy the bytes we want from that page to an array in the kernel.

There's something else to worry about here. Suppose the user passes `0x80200000` as the text address. That's the start of our kernel code. The kernel can certainly read it. But if we read wherever the user points, couldn't they even ask the console to print the kernel's code?

## Putting the Second Byte on an Unmapped Page

We can do this experiment on Linux without even starting QEMU. Open `test_ranges` in `~/cppos-lab/mine/test/space.cpp`. Last time we mapped the following page in `first`, with `rx` at the start and a whole lot of zeros after it.

```cpp
Check(first.map(kCode, Access::kExecute, "rx", sizeof("rx")));
```

Find `Check(!first.read(buffer, kCode + memory::kPageSize - 1, 2));` in that function. Temporarily replace it with the following lines. We'll deliberately put two easy-to-spot characters in the receiving array.

```cpp
    constexpr auto kLast = kCode + memory::kPageSize - 1;
    Check(first.read(buffer, kLast, 1) && buffer[0] == 0);
    buffer[0] = 'A';
    buffer[1] = 'B';
    Check(!first.read(buffer, kLast, 2));
    Check(buffer[0] == 'A' && buffer[1] == 'B');
```

We have 4096 bytes per page here, and the starting address `kCode` is `0x201000`. So the last byte, `kLast`, is at `0x201fff`. Read one byte from here and we should get zero. But read one more and we have to look for `0x202000` on the next page. That `map` above didn't map this page in `first`.

Look at the last two `Check` calls. The first asks whether `read` reported failure. But even if it did, how do we know if it wrote the zero it read into the array? That's why the second checks whether `A` and `B` are still there.

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target host_space
ctest --test-dir build-06 -R '^host\.space$' --output-on-failure
```

We ran just this test with CTest 4.5.2 and got this at the end:

```text
100% tests passed out of 1
```

With CMake 3.28.3 the final summary line will also include `0 tests failed`. If even a one-byte read fails, check whether you put the experiment after `first.reset()`. We've already reclaimed the mapping there. If only the check for `A` fails, let's see when the copy takes place.

## Why We Wait to Copy After Finding a Page

Open `kernel/memory/space.cpp`. The first thing `Space::read` does is call `check(source, size, false)`. We want to **write** to the console, so why pass `false` for `writing`? Because the question here is what we're doing to user memory. The kernel only reads the text the user supplies. We certainly shouldn't make the user put a read-only string in writable memory.

```cpp
if (address >= memory::kUserTop || size > memory::kUserTop - address) {
    return false;
}
```

Try plugging in `0x7fffff`. Subtract it from our upper bound on user addresses, `kUserTop` (`0x800000`), and there's room for just one byte. A length of 1 passes this check, but 2 doesn't. Try the kernel's starting address from earlier, `0x80200000`, and the comparison on the left is already true. We never have to evaluate the subtraction on the right.

Why not compare `address + size` directly with the upper bound? Try `UINTPTR_MAX` and 2 from the test. Under the C++23 rules for unsigned integer arithmetic here, the sum is actually 1. We put the subtraction after the address check. Only once we know the range fits can we safely do the addition in the loop condition below. <RefLink :id="2" preview="Unsigned integer arithmetic is modular" />

```cpp
const auto kNeed = kValid | kRead | kUser | (writing ? kWrite : 0U);
for (uintptr_t cursor = address; cursor < address + size;
     cursor += memory::kPageSize - (cursor % memory::kPageSize)) {
    const auto* entry = walk(cursor, false);
    if (!entry || (*entry & kNeed) != kNeed) {
        return false;
    }
}
```

We passed `false` to `walk(cursor, false)`, so it only looks up existing mappings. If a branch is missing, it won't allocate a page for the user. Even if we find a page table entry, we still have to see whether `kValid`, `kUser`, and `kRead` are all set. We need a valid entry for a page the user can access and read. We chose `Access::kExecute` for `kCode` earlier. In this project's `permissions` that includes `kRead` too, which is why we could read zero from that page.

Look at that long expression at the end of the loop. `0x201fff` is at offset 4095 within the page, so adding just 1 takes us to the next page. At `0x202000` there's no mapping and `check` returns `false`. At this point `Space::read` hasn't even reached the copy loop. No wonder the `A` we put there hasn't budged.

Scroll back up to `kCrossing` in the same test. We used one `first.write` to put `"abcde"` and its terminating zero across two pages. But follow `first.string` on the next line. Why does it pass a length of 1 to `read` every time? We only told `string` how many bytes the array can hold. We didn't tell it which byte is the terminating zero. Give it all six slots and `string` finds the zero only on its sixth call to `read`. Give it one fewer and it has to report failure after reading `e`.

What if we know we want six bytes and just call `first.read(buffer, kCrossing, sizeof(buffer))`? Plug 6 into the copy loop in `read`. There are only two bytes left from `kCrossing` to the end of the page, so the first iteration can take only `ab`. What about the other four bytes? We have to walk the page table again with the start of the next page to find `cde` and the terminating zero. Nothing requires the page pool to allocate adjacent virtual pages next to each other in physical memory.

::: warning An exception for zero-byte checks
You can't tell whether page zero is mapped by trying `read(buffer, 0, 0)`. The address is below the upper bound and the requested byte count is zero, so we never enter the page lookup loop. Change the length to 1 to see that page zero really doesn't allow a read.
:::

Replace the six experimental lines with the original `Check(!first.read(buffer, kCode + memory::kPageSize - 1, 2));` and rerun the host test above. Let's actually put the `h` and `e` from the beginning in memory and see how much the choice of `Space` affects the result of `read`.

## How One Address Gives Us Two Different Letters

Open a new file for the experiment. We'll borrow just the memory management code from the project we're writing by hand. That lets us leave the kernel sources alone and saves us from rebuilding the RV64 program every time we try another letter.

```bash
mkdir -p ~/cppos-lab/lab/ch06
cd ~/cppos-lab/lab/ch06
```

Write the next two blocks back to back. We'll read two bytes from `0x1fff`, right at the end of the page at `0x1000` and the start of the one at `0x2000`. We've deliberately made the first page writable in both address spaces so we can put a different letter at the end of each.

```cpp
#include <cstdio>

#include "kernel/memory/space.hpp"
#include "test/check.hpp"

int main() {
    Space left;
    Space right;
    Check(left.create() && right.create());
    Check(left.map(0x1000, Access::kWrite));
    Check(right.map(0x1000, Access::kWrite));
    Check(left.write(0x1fff, "h", 1));
    Check(right.write(0x1fff, "m", 1));

    char pair[] = {'?', '?'};
    Check(!left.read(pair, 0x1fff, 2));
    std::printf("missing: %c%c\n", pair[0], pair[1]);
```

We want to write just one letter at the end of the page, so we give `write` a length of 1. If you absentmindedly use `sizeof("h")`, even the `h` won't get written this time. Counting the terminating zero makes two bytes and the second falls on a page we haven't mapped yet. The entire write fails.

Now add the second half. We'll supply the initial contents when we map the second page, so we can make it read-only. That lets us try writing two letters at the end of a page too.

```cpp
    Check(left.map(0x2000, Access::kRead, "e", 1));
    Check(right.map(0x2000, Access::kRead, "y", 1));
    Check(left.read(pair, 0x1fff, 2));
    std::printf("left: %c%c\n", pair[0], pair[1]);
    Check(right.read(pair, 0x1fff, 2));
    std::printf("right: %c%c\n", pair[0], pair[1]);

    Check(!left.write(0x1fff, "XY", 2));
    Check(left.read(pair, 0x1fff, 2));
    std::printf("after write: %c%c\n", pair[0], pair[1]);
}
```

Save your changes. We deliberately used `%c` twice so `printf` prints the two characters in the array separately. There's no terminating zero in `pair` at all. Use `%s` and it would keep looking beyond the array.

Next we'll compile from the project root. `-I.` lets the compiler find headers whose paths start with `kernel` and `test` from here. Remember `test/poison.cpp` from the host tests at Station 2? When we allocate and reclaim pages on the host, we use its `SetAccessible` to tell AddressSanitizer which pages are accessible, so we have to compile with `-fsanitize=address` too. We're using the host C++23 compiler. Don't add the headers intended for RV64.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -O1 -fsanitize=address,undefined \
    ~/cppos-lab/lab/ch06/address.cpp kernel/memory/pages.cpp \
    kernel/memory/space.cpp test/poison.cpp -o ~/cppos-lab/lab/ch06/address
~/cppos-lab/lab/ch06/address
```

```text
missing: ??
left: he
right: my
after write: he
```

Compare the second and third lines. Both times we read two bytes starting at `0x1fff`, even into the same array, `pair`. All we changed was the object we called `read` on. If the address and length alone could tell the kernel which memory to read, should we send `he` or `my` to the serial port?

Open `Space::walk`. Just after the initial bounds check there's a line `Page* table = root_.get();`. This is where the two calls start heading for different physical pages. `left` has its own root page table and so does `right`. Even if the same address gives us identical indices at every level, we're using those indices to look in different arrays.

To work out the indices by hand, try `0x2000` on the second page. A page takes `0x1000` bytes, so dividing the address by the page size gives page number 2. All the addresses in this example are low. We use index 0 for both the root page table and the intermediate level, and only at the last level do we use index 2. Entry 2 in the last-level table for `left` points to the page holding `e`. Switch to entry 2 in the last-level table for `right` and you find the page holding `y`.

That's why we've kept calling `0x1fff` a user address. Even if you cast that number to a pointer on the host and read from it directly, Linux has no idea what we wrote in `left`. In this little experiment we haven't given our own page tables to the processor running Linux. Like `pair`, those tables are just data our C++ program manages. We can read `he` precisely because `read` itself translates the user address to a particular byte in the page pool.

## How the Two Bytes Come Together

We saw `he` with two `%c` conversions, but how did the kernel know to switch pages halfway through the copy? Go back to the `while` loop in `Space::read`. We need to work out two lengths here. How many slots in the receiving array are still empty? And how many bytes can we take from the current position to the end of the physical page?

```cpp
const auto* page = frame(*walk(source, false));
const auto  kBytes =
    std::as_bytes(std::span(page->words)).subspan(source % memory::kPageSize);
const size_t kCount = std::min(output.size(), kBytes.size());
CopyBytes(output.data(), kBytes.data(), kCount);
output = output.subspan(kCount);
source += kCount;
```

Remember that `Page` stores eight-byte `uint64_t` words? If we indexed `words` directly, an in-page offset of 4095 would be wildly out of range. Here `std::as_bytes` lets us view the same memory as bytes, and `subspan` skips the part at the start that we don't need. We haven't copied a whole page into a temporary array. All we have is a view of the remaining part of that page.

Set `source` to `0x1fff` and division by the page size leaves a remainder of 4095. That leaves just 1 in `kBytes.size()`, while `output.size()` is still 2. We copy only one byte this time, writing `h` to `pair[0]`. Once we advance the start of `output` by one position, the remaining view contains only `pair[1]`. We also add 1 to `source`, which now points right at `0x2000`, the start of the next page.

On the next iteration we execute `walk` again. We've used up the physical page we got last time, so we need to look up a page again with the new user address. This time the offset within the page is zero. `kBytes` has a full 4096 bytes, but the receiving array has only one slot left. Taking the smaller length gives us another one-byte copy, putting `e` right in `pair[1]`. Now `output.empty()` is true. We can't tack on a zero just to make a string.

One reminder: we can use `*walk(...)` directly here because we checked the entire range before entering the loop. Right now the user program has stopped to wait for the kernel, and no other processor is removing its mappings at the same time. If one day some other code can change that same page table between our check and the copy, checking once won't be enough. We'll also have to keep the mappings valid throughout the copy.

## Why a Read-Only Second Page Leaves the First Page Unchanged Too

The last line is even more interesting. We could write `h` at the end of the page, so why can't we write even the `X` when we switch to `XY`? Would two separate one-byte writes give a different result? Add the following before the closing brace in `address.cpp`, then compile and run with the `clang++` command above.

```cpp
    Check(left.write(0x1fff, "X", 1));
    Check(!left.write(0x2000, "Y", 1));
    Check(left.read(pair, 0x1fff, 2));
    std::printf("two writes: %c%c\n", pair[0], pair[1]);
```

```text
two writes: Xe
```

All we did was turn one call into two. The original `write` request crossed a page boundary. `check` needed to find `kWrite` in both page table entries, but the second page only allowed reads, so the request changed no bytes at all. Now we write `X` on its own and have to check only the first page. By the time the write of `Y` fails, the first call is already over. The later failure doesn't undo the `X`.

Look back at `map` too. How could it put `e` into a new read-only page? We ask the pool for a page, copy the initial contents into it, and only then write the page table entry with its permissions. By the time the user can find the page through the page table, `e` is already there. The user just can't change it anymore. We used the same approach to load ELF code and constants into user pages at Station 5.

Next we'll send the text we receive to the serial port. Suppose we print each character as soon as we read it. If reading the second page fails, can we take back the letters we've already sent? Let's [prepare a 512-byte array](./03-write.md) in the kernel and finish reading before we send anything out.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: Supervisor Address Translation and Protection Register" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="2" author="ISO C++ Working Group" title="C++ working draft: Fundamental types, unsigned integer arithmetic" url="https://eel.is/c++draft/basic.fundamental" />
</ReferenceCard>
