---
title: "One Global Variable, Two Processes: What Each One Reads"
description: "We launch the same check.elf twice and compare the writable ELF segment with the two page tables to check the child's initial value and the 73 the parent left behind."
chapter: 13
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch13-isolation/01-private-pages.md
  source_hash: 922a186d491d7d75e13b5fca0703012696435ff43b2a4e5cec62409bef1db41f
  translated_at: '2026-12-29T06:25:42+00:00'
  engine: anthropic
  token_count: 2172
---

# One Global Variable, Two Processes: What Each One Reads

Remember the first global variable we defined outside a function? We assigned it a value in one function, then read it in another function in the same source file. Sure enough, we got back the number we'd just written. Now what if we start that program twice? Both processes are changing the same global variable. Can either one read what the other wrote?

Typing `hello` twice in a row in [the shell we wrote last time](../ch12-shell/index.md) won't actually let us try this. The shell waits for the first `hello` to finish before it'll read another line. By the time you type it again, the first process has already given back all the pages it used. And even if we get the same piece of memory both times, we zero each page as we take it, so the second process won't see what the first one wrote.

I'd like the first process to stick around a little longer. Let's have it set the global variable to 73, then start a child of its own running the very same program. What do you think the child will read when it first enters `Main`, zero or 73? Once the child has written 37 and exited, we'll go back to the parent and see if its 73 is still there.

## We've Already Done Half the Experiment

Open a Linux terminal and go to the project you've been working on since Station 12. Let's give this build a directory of its own, `build-13`, and stick with the LLVM 20 installation and bare-metal C++23 headers we set up earlier. If you're still trying commands at `cppos>`, type `exit` to get back to your shell prompt before you go on.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-13 -G Ninja -DBUILD_TESTING=ON
cmake --build build-13 --target host_space
ctest --test-dir build-13 -R '^host\.space$' --output-on-failure
less test/space.cpp
```

This time we only need to build `host_space`. Take a look at `test/CMakeLists.txt` and you'll see that `host.process` is the only test that needs the path to `hello.elf`.

> I've seen an older version of the project that passed this path to every test. When I built just `host_space`, CTest reported `Unable to find build dependency` and marked the test `Not Run`. If your older copy has the same problem, press `q` to quit `less`, check your `add_test` calls against the ones in `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch12-shell/test/CMakeLists.txt`, and try again after making the changes. If you haven't updated your reference project yet, you can also build the program it's looking for:
>
> ```bash
> cmake --build build-13 --target kernel_app_hello
> ```
>
> Run the `ctest` command above again. Once the test passes, type `less test/space.cpp` to get back to the code.

Once you see that `host.space` has passed, type `/test_ranges` in `less` and press Enter. Back at Station 3, we created two `Space` objects named `first` and `second`. I've picked out a few checks from that test that matter for our experiment. You don't need to write them again.

```cpp
Check(first.create() && second.create() && !first.create());
Check(first.satp() != second.satp());
Check(first.map(kPrevious, Access::kWrite));
Check(first.map(kBoundary, Access::kWrite));
Check(second.map(kBoundary, Access::kWrite));
```

Let's go back and see what value we gave `kBoundary`. A page table at the lowest level holds 512 entries, each covering one 4096-byte page of memory. That works out to exactly 2 MiB per table. So we chose `0x200000` as the boundary and called the start of the page just before it `kPrevious`. See how both address spaces let us map a writable page at `0x200000`? Try mapping the same address again in `first`, though, and the original test's `Check(!first.map(...))` expects that second attempt to fail.

We start two bytes before the boundary and write `abcde`, terminating zero and all. Count it out on paper. The two bytes left on the first page hold `a` and `b`, so `c` lands just across the boundary. Read one byte from `0x200000` in `first` and we should get `c`. But right after reading back the whole string `abcde`, the original test goes out of its way to do this:

```cpp
Check(second.read(buffer, kBoundary, 1) && buffer[0] == 0);
```

The address hasn't changed. What changed is the object we're calling `read` on. Ask `first` to look up the address and it starts at the root page table for `first`. Switch to `second` and the lookup starts at a different root. Each of those two `map` calls took a page from the pool, so the physical page numbers at the ends of the two page table walks are different. We've only ever written to one of those pages. The other is just as we got it.

So if all we know is that `first.satp() != second.satp()` holds, can we be sure neither side can read the other's data? Think back to the mappings we set up for the kernel in `Space::create`. Every process has its own root, yet they all map the kernel code to the same physical memory. Different roots give us the freedom to set up the mappings independently. To see which pages the two addresses actually refer to, we still have to look at the physical page numbers in the page table entries.

Press `q` to get back to the terminal. What we just ran there was a host test, and our own C++ code did the page table walks. The processor didn't use the `satp` values we just set up to execute RISC-V instructions. After the scheduler switches back and forth between two processes a few times, will the processor still read the right bytes for each one? I'd like to do the other half of the experiment in QEMU.

## Have check Start Another Copy of check

In `mine`, create `user/diagnostics/check.cpp`. We'll have it run some other checks later. For now, we just need enough code for the parent and child to change the variable once each. I've included the headers we'll need later, too, so we can pick up where we left off in the sixth article.

```cpp
#include <stddef.h>
#include <stdint.h>

#include "kernel/memory/page_config.h"
#include "kernel/process/process_config.h"
#include "user/runtime/runtime.hpp"

namespace {
volatile unsigned  g_probe;
constexpr unsigned kParentValue = 73;
constexpr int      kChildStatus = 37;
}

int Main(const char* args) {
    if (g_probe != 0) {
        Print("check: nonzero bss\n");
        return 1;
    }
    if (args[0] != '\0') {
        g_probe = kChildStatus;
        return static_cast<int>(g_probe);
    }
    g_probe = kParentValue;
    const long kPid = Spawn("check", "child");
    if (kPid < 0 || Wait(kPid) != kChildStatus || g_probe != kParentValue) {
        Print("check: isolation failed\n");
        return 1;
    }
    Print("check: private pages ok\n");
    return 0;
}
```

We wrote just one `Main`. How do we know whether it's the parent's turn or the child's? Look at the argument string we pass to `Spawn`. If all the shell reads is `check`, the arguments it passes to `Main` form an empty string. When the parent asks the kernel to start another copy of `check`, it gives the child the string `child`. The child sees a `c` at the start, so it writes 37 and returns.

In fact, we never even compare the string against the word `child`. All we check is whether the argument string is empty. If you pass an empty string as the second argument to `Spawn`, the child will run the parent's code too, starting yet another `check` with no arguments, and so on until we run out of slots.

One more little detail: I've marked `g_probe` as `volatile`. Think about it. The parent has just written 73 to `g_probe`. The name is visible only in this source file, and we don't pass the variable's address to any function afterward. Yet we specifically want the parent to read it again when `Wait` returns. In C++23, reads and writes to this variable through a `volatile` lvalue are observable behavior. We're using that to keep the reads and writes in place. <RefLink :id="1" preview="Access to volatile objects and observable behavior in C++23." /> To find out which page the parent and child actually read, though, we still have to check their respective page tables.

Save your changes. Open `cmake/rv64.cmake` and find `foreach(source IN ITEMS` in `cppos_image`. I put `user/diagnostics/check.cpp` between `cat` and `hello`:

```cmake
            user/commands/cat.cpp
            user/diagnostics/check.cpp
            user/commands/hello.cpp
```

We only need to list it once. We want the kernel to run one compiled program twice. List the source file twice as well and CMake will try to create two targets with the same name.

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target kernel
llvm-readelf -lW build-13/kernel-programs/check.elf
```

## Why There Aren't Even Four Zero Bytes in the File

In the `check.elf` I built for the regular kernel, I got two `LOAD` lines. In the segment-to-section mapping below them, segment `01` corresponds to `.bss`. The size of your compiled code may differ from mine. It's the second line we're interested in.

```text
Type   Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align
LOAD   0x001000 0x0000000000010000 0x0000000000010000 0x000186 0x000186 R E 0x1000
LOAD   0x002000 0x0000000000011000 0x0000000000011000 0x000000 0x000004 RW  0x1000
```

Look at the writable segment starting at `0x11000`. `MemSiz` asks for four bytes, but `FileSiz` gives us zero. We put `.bss` in the writable segment in `scripts/user.ld`, and all we need here is room for `g_probe`. The ELF loading rules say to fill any extra space in memory beyond the bytes in the file with zeros. <RefLink :id="2" preview="When p_memsz exceeds p_filesz in a PT_LOAD segment, the extra bytes are filled with zeros." />

Remember that odd-looking check in `map_segment` back at Station 5? Why call `space.map` when `kLeft` is already zero? Plug in the numbers from that line we just read. If we skipped the mapping as soon as we ran out of bytes in the file, there wouldn't even be a page at `0x11000`. How would we ever read a zero there? As it stands, we take a zeroed page from the pool. Its first four bytes are already zero, so there's nothing to copy from the ELF file.

Now compare `PhysAddr` and `VirtAddr`. Why are the addresses in those two columns the same? In `kernel/process/elf.cpp`, we use the virtual address from the program header to set up the mapping. We don't get an actual physical page until `Space::map` calls `Pages::take()`. Just because you see `0x11000` in an ELF file before we've even run it, don't assume the parent and child both wrote their numbers to physical address `0x11000`.

## Checking the Child's Return Value in the Emulator

```bash
cmake --build build-13 --target run
```

When `cppos>` appears, type just `check`. Add an argument and we'll go straight into the child's branch. Once the prompt comes back, type `exit`. Here's what I got with this version:

```text
cppos> check
check: private pages ok
cppos> exit
all processes reaped, free pages: 256
```

Can you spot a 37 anywhere in those lines? Look back at the child's `return`. It converts the value it just read to `int` and hands it back. If `Wait(kPid)` got anything other than 37, the parent would print `check: isolation failed`. And even if the child did set the variable to 37, the parent still has to read 73 again from its own `g_probe` when it resumes. By making the child check for zero right at the start, we can also tell whether the parent's 73 had already leaked through by the time the child started.

::: warning
If you see `check: nonzero bss`, go back and check `page.words.fill(0)` where we take a page and the mapping for the writable segment where we load the program. Don't put `g_probe = 0;` at the start of `Main`. The value at program startup is exactly what we're trying to check.

If the shell can't find `check`, use `ls` to see which names are in the directory, then go back to the terminal and check that `foreach` and the build directory. We haven't changed the text of `help` yet, so you won't find it there for now.
:::

So far, we've only accessed memory we're allowed to read and write. What will the processor do if a user program tries to read kernel code that doesn't belong to it? In the next article, we'll [build fault, the lab's permission test, into the system we run in the emulator](./02-fault.md). One word of warning: right now, the kernel still shuts down on a page fault.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="The as-if rule: observable behavior" url="https://en.cppreference.com/w/cpp/language/as_if.html" />
<ReferenceItem :id="2" author="System V ABI" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/elf/07-pheader.html" />
</ReferenceCard>
