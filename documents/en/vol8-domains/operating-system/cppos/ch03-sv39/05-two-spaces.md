---
title: "One Virtual Address, Two Trees: Independent Reads, Writes, and Permission Checks"
description: "We map the same address in two Space objects on Linux, check which character the other address space reads, and verify that a write crossing into a code page fails."
chapter: 3
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch03-sv39/05-two-spaces.md
  source_hash: 9ea26df5710974e17b77d4148bf7c440048d6d459d6ca767427b32622937be70
  translated_at: '2026-12-29T06:14:20+00:00'
  engine: anthropic
  token_count: 1683
---

# One Virtual Address, Two Trees: Independent Reads, Writes, and Permission Checks

We write `"abcde"` starting at `0x1ffffe`. You can probably already work out [the two copies from the last article](./04-copy.md). The end of the first page gets `a` and `b`, and the start of the next gets `c`, `d`, `e`, and the terminating zero. Now if we ask you to read one byte from `0x200000`, will you get `c`?

We deliberately left out whose `read` we’re calling. Suppose we used `first.write` for that write, but now we use `second.read` and `second` also has a readable, writable page at the same address. Do you think we’ll still read `c`?

## Whether a change on one writable page shows up on the other

Create `pair.cpp` in `~/cppos-lab/lab/`. For now we’ll read and write just one byte at `0x200000`. If we get the wrong value back, we won’t have to suspect the page-by-page loop we wrote last time too.

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <cstdio>

int main() {
    Space first;
    Space second;
    Check(first.create() && second.create());
    Check(first.satp() != second.satp());
    constexpr uintptr_t at = 0x200000;
    Check(first.map(at, Access::kWrite));
    Check(second.map(at, Access::kWrite));
    Check(first.write(at, "c", 1));
    char a = '?';
    char b = '?';
    Check(first.read(&a, at, 1));
    Check(second.read(&b, at, 1));
    Check(a == 'c' && b == 0);
    Check(second.write(at, "Z", 1));
    Check(first.read(&a, at, 1));
    Check(second.read(&b, at, 1));
    Check(a == 'c' && b == 'Z');
    std::printf("first=%c second=%c\n", a, b);
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/pair.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/pair && ../lab/pair
```

We deliberately initialized `b` to a question mark. If `read` reports success but forgets to write a byte to the buffer, you’ll catch the problem at `b == 0`. Once `second` had written a `Z` of its own, we read back `first=c second=Z`.

You might think `first.satp() != second.satp()` already tells us the answer. But didn’t we just put mappings for the very same kernel code in both trees? Different root tables tell us only that our walks start in different places. Looking up `0x200000` still takes us through root entry 0, middle entry 1, and bottom-level entry 0 in both trees. Only when we see that changing a byte on one side leaves the other untouched do we know the two calls to `map` got us different data pages here.

Temporarily replace `kWrite` in `second.map` with `kRead` and rerun the compile and run command above. Follow the program down. `first.read` still reads `c` into `a`, and the first `second.read` still reads zero into `b`. So why does `Check(second.write(...))` report an error? We gave only `first` write permission. We want `second` to fail to write, but the check here is still expecting it to succeed!

Change the corresponding check to `Check(!second.write(at, "Z", 1));` and the later `b == 'Z'` to `b == 0`, then run it again. A null character won’t show up when printed, so we have to see whether `Check` reports an error. Restore the original program when you’re done.

## Taking a string across two bottom-level tables

We’d like to exercise cross-page reads and writes every time we run `check` from now on. Copy only `test/space.cpp` from your local reference project. Don’t overwrite the `kernel/memory/space.cpp` we just finished. Besides crossing pages, this test checks whether `map` returns the pages it borrowed when there were just two available.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch03-sv39"
cp -i "$ref/test/space.cpp" test/space.cpp
```

If you already have a test with the same name, `cp -i` will ask whether to overwrite it. Answer `n` and compare the two tests with `diff -u test/space.cpp "$ref/test/space.cpp"`. Keep any experiments you’ve added and fill in the checks we need this time. Find the following lines near the start of `test_ranges()`. Notice that the addresses `kCode` and `kBoundary` are exactly one page apart.

```cpp
Check(first.map(kPrevious, Access::kWrite));
Check(first.map(kBoundary, Access::kWrite));
Check(!first.map(kBoundary, Access::kWrite));
Check(first.map(kCode, Access::kExecute, "rx", sizeof("rx")));
Check(second.map(kBoundary, Access::kWrite));
```

Compare the first two lines with our previous experiment. `0x1ff000` and `0x200000` are also just one page apart, but this time the bottom-level index wraps from 511 to 0 and the middle index changes from 0 to 1. When we cross that boundary, even the bottom-level table we use to look up the page number changes.

Here are the permissions we just set. Pages marked `RW` allow reads and writes. `RX` marks a readable, executable code page that you can’t modify with `write`. <RefLink :id="1" preview="The R, W, and X bits in RISC-V page table entries and user access permissions." />

| User page start address | `first` | `second` |
| --- | --- | --- |
| `0x1ff000` | RW | Unmapped |
| `0x200000` | RW | RW, a separately allocated page |
| `0x201000` | RX, starts with `rx` and a zero | Unmapped |

Click the first example, “Across two writable pages,” then switch the selected page table to `second`. There’s somewhere to put the last four bytes, but we can’t even find a mapping for the first two. Next, click “Second page not writable” to switch back to `first`. Change the operation from writing to reading and see whether we can now read the code page that just turned us away.

<CpposPageWalk scene="range" />

Now click the third example, “Second page unmapped,” and see whether the operation has switched back to writing. The starting page is itself a code page, so we can’t write even the first byte. Switch to reading to get the case where the first page is readable and the second is unmapped. That corresponds to the last check below. The demo shows only how permissions are checked. To see the bytes in memory, we’ll need to run the tests.

```cpp
Check(!first.write(kCode - 1, "x", 2));
Check(first.read(buffer, kCode - 1, 1) && buffer[0] == 0);
Check(!first.read(buffer, kCode + memory::kPageSize - 1, 2));
```

The first line tries to write starting at `0x200fff`, so the second byte lands right at `0x201000`. If you checked only the return value, even a function that wrote `x` before reporting an error would pass. Next we read back `0x200fff` to see whether the original zero is still there. How do we know it was zero? Because our earlier write of `abcde`, even counting the terminating zero, went only as far as `0x200003`.

Look a little farther up at the two calls to `first.string`. Give it six slots and the last one just fits the terminating zero. Give it only five and we get all the letters but miss the terminating zero, so `string` has to return `false`. We then have `second` read `0x200000` again. It still reads zero, just as it did the first time we read into `b` in the little program above.

::: warning These are the mappings from the Linux test
When we get to `boot/kernel.cpp`, the kernel will create two new `Space` objects. We’ll map `0x10000` in both of them, with only read access in the second tree. If you select `second` in the experiment above and enter `0x10000`, of course it’ll show up as unmapped. The two programs each call `map` with different addresses.
:::

## Adding the test to the project from Station 2

Go back to your own project and open the top-level configuration file.

```bash
cd ~/cppos-lab/mine
```

Find `set(PORTABLE_SOURCES` and add `kernel/memory/space.cpp`, the file we used to implement the page tables. Remember to move the closing parenthesis after `pages.cpp` down to the next line.

```cmake
set(PORTABLE_SOURCES
    kernel/memory/pages.cpp
    kernel/memory/space.cpp)
```

Then open `test/CMakeLists.txt` and replace the original `foreach(suite IN ITEMS pages)` with the following. The loop we wrote last time will create another target, `host_space`, for `space`. Its name in CTest is `host.space`.

```cmake
foreach(suite IN ITEMS pages space)
```

We’ll start a fresh `build-03` and run just the Linux page table test this time.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-03 -G Ninja
cmake --build build-03 --target host_space
ctest --test-dir build-03 -R '^host\.space$' --output-on-failure
```

Notice the name after `--target` in the build command has an underscore, while `ctest -R` needs the test name with a dot. Since `-R` takes a regular expression, we use `\.` for the dot in the middle of the name. <RefLink :id="2" preview="CTest uses -R to select test names by regular expression." />

If you can’t find `host_space`, check whether `BUILD_TESTING` is off in the configuration. Add `-DBUILD_TESTING=ON` at the end of the configure command to turn it back on. If the linker can’t find the definition of `Space::map`, check `PORTABLE_SOURCES` again. If you’ve already seen `check failed in`, open `test/space.cpp` at the line number it gives you and see whether the failure was in the permission check or in reading back the original byte.

Scroll down to `main`. Below `map_failure()` and `test_ranges()` there’s another function called `transfer_ownership()`. Here we move a tree from one object to another. [Next time we’ll start with the free page counts before and after the handoff](./06-release.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA · PTE permission bits" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
  <ReferenceItem :id="2" author="Kitware" title="ctest(1) · Run Tests" url="https://cmake.org/cmake/help/latest/manual/ctest.1.html" />
</ReferenceCard>
