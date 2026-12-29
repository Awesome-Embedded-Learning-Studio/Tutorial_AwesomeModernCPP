---
title: "Finding the Line That Reads a Page After Returning It"
description: "We teach AddressSanitizer on Linux about borrowing and returning pages, try reading a returned page, then use CTest to check pool exhaustion and reallocation."
chapter: 2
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
  source: documents/vol8-domains/operating-system/cppos/ch02-frames/06-host-tests.md
  source_hash: 6e7de2fb403ffa6f9e6cb11b05a42a6e9efe1bf77baa6e03b8f612a96f54fb19
  translated_at: '2026-12-29T06:07:30+00:00'
  engine: anthropic
  token_count: 2656
---

# Finding the Line That Reads a Page After Returning It

[Last time we stepped past a closing brace](./05-owner.md) and the free page count went from 255 back to 256. But what if we saved the address in another pointer before returning the page? Even if `unique_ptr` returns the page for us, how could it know everywhere we’ve copied the address? That other pointer still holds the original address.

This time we’ll read the first number on a page as soon as we’ve returned it. Put this deliberately broken program in `lab`, not in the kernel’s startup code.

```bash
cd ~/cppos-lab/mine
```

```cpp
#include "kernel/memory/pages.hpp"
int main() {
    auto& pool = Pages::self();
    auto* page = pool.take();
    if (!page || !pool.release(page)) return 1;
    return static_cast<int>(page->words.front());
}
```

We use the number we read on line 6 as the exit status. Since `take` already zeroed it, if the program makes it through that read, the terminal will actually get a 0 for success. But this is exactly the line where we want an error.

## The pool knows the page came back, but does the checker

This time we’re using AddressSanitizer on Linux. We’ll call it ASan from here on. When we compile the program, we can have Clang insert checks wherever it reads or writes memory. When you run it, ASan uses a separate region of memory to track which addresses are accessible. The `shadow` you’ll see in the error report is this shadow memory that holds the markings. <RefLink :id="1" preview="How to compile and link with AddressSanitizer and read its error reports." />

But we never used `delete` to return a page, and we didn’t destroy the `Page` object in `frames_` either. Think about that `page->words.front()` line. It still reads the first element in an array. What’s out of bounds about that? We’ve set a `bool` off to one side to `false`. How could ASan know that a different piece of memory is now off limits? This is where we need to replace [the `SetAccessible` implementation we left for later](./03-pool.md).

We’d like a source file and line number when a check fails. We already created a `test` directory in Station 1. Now let’s get a little Linux-only helper from our local copy of the reference project. If you’ve already done this, `cp -n` will leave your existing file in place. You can open it and check it against the original.

```bash
cd ~/cppos-lab/mine
cp -n ~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch02-frames/test/check.hpp test/
```

Put the following in `test/poison.cpp`. `Check` comes from the header we just copied. It uses `std::source_location`, available in C++23, to record where it was called. If the condition we pass it is false, you’ll see the filename, line number, and function name on standard error, then the program will terminate.

```cpp
#include <sanitizer/asan_interface.h>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/pages.hpp"
#include "test/check.hpp"

void Require(bool condition, [[maybe_unused]] const char* message) {
    Check(condition);
}

void SetAccessible(const Page& page, bool enabled) {
    if (enabled) {
        __asan_unpoison_memory_region(&page, sizeof(page));
    } else {
        __asan_poison_memory_region(&page, sizeof(page));
    }
}
```

When we return a page we pass in `false`, so we use `poison` to mark the page starting at `&page` inaccessible. Next time we borrow it with `take`, `unpoison` removes that marking. Notice what `sizeof(page)` measures. The reference here refers to a `Page`, so we get 4096 bytes. ASan’s interface imposes alignment constraints on the range we mark. Both our starting address and page size are already multiples of 4096. <RefLink :id="2" preview="LLVM’s asan_interface.h on poisoning, unpoisoning, and querying addresses." />

We still need the empty function in `kernel/memory/page_access.cpp` for the kernel. Compare the following command with the ones from the last few articles. We’ve switched the last source file to `test/poison.cpp`. If you list both files, the linker will find two definitions of `SetAccessible`.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -O1 -fsanitize=address,undefined \
    ../lab/stale.cpp kernel/memory/pages.cpp test/poison.cpp -o ../lab/stale
../lab/stale
```

We’ve added `-g` so the debug information includes source filenames and line numbers. We’ve passed `address` to `-fsanitize`, along with the `undefined` we used in Station 1, so the compiler can also check for some kinds of undefined behavior. We compile and link with a single `clang++` command here, which pulls in the Linux sanitizer runtimes at link time.

If you’re missing `sanitizer/asan_interface.h` or the linker can’t find the matching `libclang_rt.asan`, run `clang++ --version` to check your current compiler version. The runtime goes with Clang and is listed in [the tools on the home page](../index.md#动手之前要备好的工具). Its version needs to match the compiler’s. Bare-metal headers won’t fill that gap.

## This time we want an error

Here are the first two lines of our report. The process ID and addresses will differ on your machine. Look at the access size and the name of the error.

```text
==779131==ERROR: AddressSanitizer: use-after-poison on address 0x633448fd9000 at pc 0x63344864435c bp 0x7ffc9d70d450 sp 0x7ffc9d70d448
READ of size 8 at 0x633448fd9000 thread T0
```

We read a `uint64_t`, so the report says we read 8 bytes. Now scroll down to `SUMMARY`. We compiled and ran `stale.cpp` in a temporary directory, `/tmp/cppos-probes-y9x8d96q/ch02-frames`, this time, so the path in our report differs from yours under `../lab`:

```text
SUMMARY: AddressSanitizer: use-after-poison /tmp/cppos-probes-y9x8d96q/ch02-frames/stale.cpp:6:41 in main
```

Open your own `stale.cpp` and look at `page->words.front()` on line 6. We’d just returned the page on the previous line, and ASan reported the error right where we read that number. If you see only addresses and no filenames, use `command -v llvm-symbolizer` to look for the tool that translates instruction addresses into source locations. Put the LLVM tools directory that matches your Clang back on `PATH` and run `../lab/stale` again.

::: warning The check works only while the page is marked inaccessible
If we read a page right after returning it, ASan can see that the address is still marked inaccessible. But what if someone else has already borrowed the same page? To zero it for the new borrower, `take` has already called `unpoison` to remove the marking. Ask ASan about the old and new pointers now and you’re asking about exactly the same address. How could it tell who borrowed it?

We ran a comparison. Before line 6, we borrowed another page, verified that the address was the same, and set the first number to 23 through the new pointer. This time we actually read 23 through the old pointer, and the `use-after-poison` we saw earlier was gone. But the page now belongs to someone else. A clean report doesn’t give us permission to read or write through the old pointer. And don’t mistake a Linux check for hardware protection on RV64. The kernel’s `SetAccessible` is still an empty function.
:::

Leave that example of deliberately misusing a pointer in `lab`. Go back to `mine`. The checks we’ll write next are the ones we can run on every build.

## Borrowing all 256 pages

Create `test/pages.cpp`. We want to empty the pool before returning the pages one by one, so we’ll need to remember every address we get. That’s why we have an array called `all` with 256 pointers in it. The pages themselves are still in the original pool.

```cpp
#include "kernel/memory/pages.hpp"

#include <stdint.h>

#include <sanitizer/asan_interface.h>

#include "kernel/memory/page_config.h"
#include "test/check.hpp"

int main() {
    Page* all[memory::kPageCount];
    for (auto& page : all) {
        page = Pages::self().take();
        Check(page != nullptr && reinterpret_cast<uintptr_t>(page) % memory::kPageSize == 0);
        page->words.back() = 99;
    }
    Check(Pages::self().take() == nullptr && Pages::self().available() == 0);
    Page foreign{};
    Check(!Pages::self().release(&foreign));
    Check(!Pages::self().release(nullptr));
```

Leave the closing brace of `main` for the next snippet. We’ve just tried a 257th allocation, as well as returning a page from outside the pool and a null pointer. Now it’s time to return our pages. This time we’ll just ask ASan whether we can still read an address, without actually reading it.

```cpp
    for (auto* page : all) {
        Check(Pages::self().release(page));
        Check(__asan_address_is_poisoned(page) != 0);
        Check(!Pages::self().release(page));
    }
    auto* page = Pages::self().take();
    Check(__asan_address_is_poisoned(page) == 0);
    Check(page != nullptr && page->words.back() == 0);
    Check(Pages::self().release(page));
    Check(Pages::self().available() == memory::kPageCount);
}
```

Every time we return a page, we use `__asan_address_is_poisoned` to ask whether the start of that page is off limits yet. The `!Pages::self().release(page)` that follows tries a second return. Notice that we’re only querying the marking now. Unlike our first program, we never actually read a page after returning it.

So what’s `page->words.back()` checking? As we emptied the pool, we wrote 99 to the end of every page. That way, whichever page we get at the end, the 99 at the back must be cleared. If we’d written 99 only at the start of the first page, we might get a different page and read 0 even if the zeroing code never ran. Now clearing just `front()` won’t pass this check. Checking the end still doesn’t cover every number in the middle, though, so keep [our earlier experiment that counted nonzero values across the whole page](./04-reuse.md) too.

## Keeping RISC-V instructions out of the Linux program

In Station 1 we set `CMAKE_TOOLCHAIN_FILE` in the top-level `CMakeLists.txt`, so the whole project was built for RV64. Look at the `test/pages.cpp` we just finished. Its `main` is only for Linux tests. But what about the pool in `kernel/memory/pages.cpp`? You need it for the tests in your terminal and we need it to borrow pages in the RV64 kernel too. We’ve gone back to letting CMake identify the compiler as it would for an ordinary Linux project. We add `--target=riscv64-unknown-elf` only when building the kernel.

The build files we need to change this time are a little long, so we’ve left the repetitive parts in the reference project. Before replacing anything, back up the build files from Station 1 outside your project. Each invocation of `mktemp -d` creates a new directory. Make a note of the location the terminal prints.

```bash
cd ~/cppos-lab/mine
backup=$(mktemp -d "$HOME/cppos-lab/lab/cmake-01.XXXXXX")
printf '%s\n' "$backup"
cp --parents CMakeLists.txt cmake/compiler.cmake cmake/rv64.cmake cmake/qemu.cmake \
    test/CMakeLists.txt "$backup/"
```

Check that the backup contains the top-level file and the `cmake` and `test` subdirectories before running the following commands. Each `diff` shows the differences between your version and the reference version. Lines starting with a minus sign are what you have now, and lines starting with a plus sign are what you’re about to put in their place. When the files differ, a return value of 1 from `diff` is normal. You’ll have to answer a `cp -i` prompt for each file you replace. If you have options of your own in there, we suggest answering `n` and merging the changes in your editor using the differences just listed.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch02-frames"
for f in CMakeLists.txt cmake/compiler.cmake cmake/rv64.cmake cmake/qemu.cmake test/CMakeLists.txt
do
    diff -u "$f" "$ref/$f"
    cp -i "$ref/$f" "$f"
done
```

We haven’t touched `test/boot.cmake`. It’s still waiting for the boot message from Station 1. If the merge goes wrong, look up the original at the same relative path in the backup directory printed earlier. You don’t need to replace any of the C++ or assembly you wrote.

Notice `PORTABLE_SOURCES` in the new top-level file. We’ve put only `kernel/memory/pages.cpp` in it. For the kernel, we pair it with `page_access.cpp` and `base/bytes.cpp` and get the bare-metal compile options from `rv64`. For the Linux tests, we build it together with `poison.cpp` into `host_core`, adding ASan and undefined behavior checks to the shared options from `common`.

If you build the whole project from scratch with tests enabled, we’ll produce three object files for the page pool alone. We’re only targeting two platforms, so where did the extra one come from? Remember the plain `kernel` and the checked `kernel_ubsan` from Station 1? Besides the copy for `host_core`, we have to compile one for each kernel. Below we’ll build only the Linux test program, so we won’t have to build either kernel.

## Running just host.pages

Start with a fresh build directory, `build-02`. The `build` directory from Station 1 has already cached a cross-compilation configuration. If you reuse it, CMake might think we’re still cross-compiling and never even create the Linux test targets. You can run the following commands in a new terminal.

If you’ve already configured `build-02` with an older compiler, replace `build-02` below and in the next article with an unused directory called `build-02-llvm20`. You don’t need to delete the old build or change any of the code in `mine`.

```bash
cd ~/cppos-lab/mine
clang++ --version
ld.lld --version
cmake -S . -B build-02 -G Ninja
cmake --build build-02 --target host_pages
ctest --test-dir build-02 -R '^host\.pages$' --output-on-failure
```

We use `host_pages` with an underscore to specify the program to build, and `host.pages` with a dot to tell CTest which check to run. The expression after `-R` matches the test name, anchored at both ends. We got just this one test in our output.

```text
    Start 1: host.pages
1/1 Test #1: host.pages .......................   Passed    0.01 sec

100% tests passed out of 1
```

If CTest says it can’t find any tests, run `ctest --test-dir build-02 -N` to see the registered names. If even `host.pages` is missing from the list, check whether you’re still using the toolchain file from Station 1 or have turned off `BUILD_TESTING`. Once you’ve switched to the new top-level file, configure again in an empty build directory and add `-DBUILD_TESTING=ON` to the configure command.

Look again at the `host.pages` line CTest printed. The `1/1` at the start is a progress indicator. We’re running just one test, so you’ll see `1/1` there even if it fails. Read across to the right. `Passed` means the test passed, and `***Failed` means it failed.

Why didn’t we see 256 anywhere? Look back at the `Check` at the end of `test/pages.cpp`. Once the last page is back, does the free page count from `available()` come back to 256? We asked the Linux test program to check that number, but we never asked it to print it!

Can we get the kernel in QEMU to print the free page count? Right now the `KernelMain` we left in `boot/kernel.cpp` still knows only the greeting from Station 1. [Next time, add the code to borrow and return pages there](./07-boot-pages.md) and let’s hear what number the kernel itself reports.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="LLVM" title="AddressSanitizer" url="https://clang.llvm.org/docs/AddressSanitizer.html" />
  <ReferenceItem :id="2" author="LLVM compiler-rt" title="AddressSanitizer public interface" url="https://github.com/llvm/llvm-project/blob/main/compiler-rt/include/sanitizer/asan_interface.h" />
</ReferenceCard>
