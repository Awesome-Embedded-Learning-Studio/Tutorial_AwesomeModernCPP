---
title: "One Program, Two Runs: Counting Process Table Entries"
description: "We run sleep twice at the same time in a terminal, then give each run in cppos its own registers, address space, and process ID."
chapter: 7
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
  source: documents/vol8-domains/operating-system/cppos/ch07-processes/01-process-table.md
  source_hash: aee7d5738b0f45382203bcb47923cc99005b5dbf5ee5ae523fe052ed1de2e917
  translated_at: '2026-12-29T06:23:52+00:00'
  engine: anthropic
  token_count: 3138
---

# One Program, Two Runs: Counting Process Table Entries

Have you ever opened the same program in two terminals at once? Say we're working on `hello` from Station 6, with the user program open on the left and the kernel on the right. Scroll down two pages on the left and the right side stays put on the first line. If we asked how many different editors you had running on your computer, you'd probably wonder when we ever opened a second one.

## Running the Same Program Twice in a Terminal

Let's try a program that doesn't even need to open a file. Open a terminal and give Bash all the lines below together.

```bash
sleep 10 & a=$!
sleep 10 & b=$!
ps -o pid,comm -p "$a,$b"
```

If you've typed `sleep 10` on its own, you probably remember waiting ten seconds for the Bash prompt to come back. Add `&` at the end and Bash runs `sleep` in the background, letting us start the second one before the first finishes. `$!` gives us the process ID of the most recent background job, so we hurry to save the first one's ID in `a` before starting the second. Then we ask `ps` to look up just those two IDs and show us their command names.

```text
    PID COMMAND
 785448 sleep
 785449 sleep
```

Your two numbers may not be consecutive and don't have to match ours. The original `sleep 10` only waits ten seconds, then ends on its own. If all you see is the table heading, try changing both occurrences of `10` to `30` and running again. The terminal may also show messages like `[1]` and `[2]`. Don't confuse the job numbers in brackets with the numbers in the left column of `ps`.

For now let's call the executable file for `sleep` on disk a program, and one running instance of it a process. We started it twice, so Linux gave each run its own process ID, or PID for short. Even when both copies of `sleep` are waiting for time to pass and executing no user instructions, you can still find two processes. <RefLink :id="1" preview="getpid returns the ID of the process making the call." />

But if all you show us is the command name in `ps`, we can still quibble. Compile a `hello` in each of two directories and you get identical filenames, yet their contents can be completely different. Can we ask Linux exactly which executable those two processes used?

Type the two `sleep` lines again and run the following while they're still waiting. Remember to use the terminal where you started them. Another window won't have `a` and `b`.

```bash
readlink /proc/"$a"/exe /proc/"$b"/exe
```

```text
/usr/bin/sleep
/usr/bin/sleep
```

Here `readlink` reads the target of a symbolic link. Look in `/proc` on Linux and you'll see plenty of directories with numbers for names. We use the process IDs in `a` and `b` to find their respective directories, and `exe` in both points to `/usr/bin/sleep`. Now even the directory matches.

Once both processes have ended, run `readlink` again and you won't find those two paths anymore. Has `/usr/bin/sleep` disappeared too? Type `ls /usr/bin/sleep` and you'll see the executable on disk is right where we left it. We can run it again tomorrow.

Back in the kernel we're about to write, this little experiment gives us a very practical requirement. Close the editor on the left and the unsaved text in the editor on the right shouldn't disappear just because the two have the same program name. When we reclaim resources, we have to be able to identify one particular run. <RefLink :id="3" preview="On Linux, /proc/pid/exe is a symbolic link to the file the process executes." />

Don't use the order in which those copies of `sleep` ran to guess how our own kernel schedules processes, though. Linux scheduled those two. Our cppos can't even sleep for ten seconds yet, let alone look up processes with `ps`. To see how two processes are doing, we have to write a process table ourselves.

## Could We Just Call run_image Again

Let's go back to [the C++23 project from Station 6 where `hello` printed using a system call](../ch06-syscalls/index.md). Stick with the Linux tools that worked for you at Station 6 and open `boot/kernel.cpp` in `mine`.

> We tested on Arch Linux. We compiled and linked with Clang 23.1.7 and LLD 23.1.7 and built the project with CMake 4.5.2. At runtime we used QEMU 11.2.0 with OpenSBI 1.8.1 as the firmware.

```bash
cd ~/cppos-lab/mine
mkdir -p ~/cppos-lab/lab
```

Don't change it yet. Find these lines in `run_image`. We've put a few neighboring statements together to look at them side by side:

```cpp
Space   space;
Context context{};
Require(LoadUser(space, context, kPrograms[0].image, ""), "ELF load");
for (;;) {
    const auto kTrap = RunUser(&context, space.satp());
```

If we only wanted to see `hello from user` twice, two consecutive calls to `run_image()` in `KernelMain` would do. But read a little further. How long do we have to wait on the first call before we get a chance to execute the second `run_image()`?

When we return from `RunUser`, the user program may only have asked to print a string. Once the kernel finishes printing, we have to go back around the `for` loop with the same `context` and `space`. We don't return from `run_image` until the user program calls `Exit`. By the time we enter again, we've already given back the previous address space. There's no way for the second `hello` to get a word in before the first finishes.

What if we load the program into `context` again right after the first print? Last time we already made `LoadUser` reject a nonempty `space`. Even if you create another address space, where's the return address the first process saved before calling the print function? How far has it got on the user stack? Once the second process has changed the registers too, where can we recover the first process's values?

The `Context` you wrote at Station 4 can record just these things. `ra` holds the function return address, `sp` points to the current position on the user stack, and `pc` holds the instruction address we'll give the processor next time. But there's an easy detail to miss. However carefully we record the number in `sp`, it doesn't contain the bytes stored on the user stack. If we give back the first process's stack pages, the second might well take them and write its own data there. When you come back with the old `sp`, how will you read back what used to be there?

That's why we'll keep `Space` and `Context` together. Whichever process you pick next time, you'll find its registers and address space in the same place. Right now each process has only one path of execution, so one set of user registers is enough. Elsewhere you may have seen a process with several threads. That's several paths of execution sharing one address space, a part we haven't implemented yet. <RefLink :id="2" preview="MIT's xv6 course explains the state a process saves in terms of its address space and thread of execution." />

## Making Room for the Second Process

Save and close that file and open `kernel/process/process_config.h`, where we set the loader's argument length last time:

Add the first three lines inside the existing `namespace process`. Keep the two lines that set the segment count and argument length too. The namespace should now look like this:

```cpp
namespace process {
inline constexpr size_t kNameSize     = 16;
inline constexpr long   kInitPid      = 1;
inline constexpr size_t kProcessCount = 8;
inline constexpr size_t kMaxSegments  = 8;
inline constexpr size_t kArgumentSize = 128;
}
```

Two constants happen to have the value `8`. We'd suggest putting the comment on the line that's easy to mix up. We use `kMaxSegments` to limit the number of loadable segments in one ELF file. How many process records can the kernel keep at once? That's what `kProcessCount` controls. Increasing the latter won't give the page pool any more pages, so we'll have to try separately to see if we can actually load that many programs.

Save your changes. Next create the header `kernel/process/process.hpp`:

Pause at the closing brace of `Process` and see which two objects we've moved out of the old `run_image`.

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <array>

#include "kernel/device/rv64/trap.hpp"
#include "kernel/memory/space.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process_config.h"

enum class State : uint8_t {
    kFree,
    kReady,
    kRunning,
};
struct Process {
    Space   space{};
    Context context{};
    long    pid   = 0;
    State   state = State::kFree;
    char    name[process::kNameSize]{};
};
```

Let's try filling in a record. When you've just found an unused one and haven't even loaded the ELF file yet, obviously no one can run with that `context`. We call an empty slot `kFree`. Once the program is loaded, with its own user stack and its entry point filled in, it can run as soon as the kernel picks it. But if you load two at once, we've only given QEMU one processor, so one of them must still be waiting its turn. We call a process that's all set to go ready, or `kReady`, and switch it to `kRunning` only when we pick it.

You might wonder whether we can still call the process running when we've entered the kernel to print on its behalf and the processor is clearly executing kernel instructions. We still mark it as running in the process table. We'll use this state to decide whether to resume that same process after printing or pick another ready process from the table. An ordinary print doesn't require a switch, so we leave it `kRunning`. When it asks to yield the processor to someone else, we'll set it back to `kReady`.

Append the next block to the same header. We'll put a number of `Process` records in a fixed-size array and give the class managing it a plural name, `Processes`. When you write `entries()`, don't miss the `&` in the return type. We're letting the caller borrow the original process table for a look.

```cpp
class Processes {
public:
    /** @brief Commit the slot only after the whole image and stack are mapped. */
    [[nodiscard]] long        spawn(Image image, const char* name, const char* args);
    /** @brief Select the next ready process in round-robin order. */
    [[nodiscard]] Process*    next();
    /** @brief Release all pages when the process exits. */
    void                      finish(Process& caller);
    [[nodiscard]] const auto& entries() const { return slots_; }

private:
    std::array<Process, process::kProcessCount> slots_{};
    size_t                                      cursor_   = 0;
    long                                        next_pid_ = process::kInitPid;
};
```

For now we only need declarations. To load a program, call `spawn`. When it's time to pick a process, ask `next`. Once a process ends, call `finish`. We deliberately track the array index and the process ID separately. Say we name the first process A. Index 0 finds A's slot, but the ID we issue to A is 1. More importantly, once A ends, we can use the slot at index 0 again, but that shouldn't give the newcomer ID 1 again.

## How Many Pages a Fresh Table Has Used

There are eight `Space` objects alone in the array. Have we quietly allocated eight root page tables already? Let's try a little experiment with the host Clang this time, without starting QEMU. Write a small program called `table.cpp` in `~/cppos-lab/lab/`:

We can check the records one by one using just the `entries` we've already implemented. We don't need any of the member functions that still lack bodies.

```cpp
#include "kernel/process/process.hpp"
#include <cstdio>
int main() {
    Processes tasks;
    size_t free = 0;
    for (const auto& p : tasks.entries()) {
        if (p.state == State::kFree && p.space.satp() == 0) {
            ++free;
        }
    }
    std::printf("free: %zu/%zu\n", free, tasks.entries().size());
}
```

When counting free slots, besides checking `kFree` we need to ask whether `Space` has taken a page for a root page table. Look back at `Space::satp()`. When it doesn't hold a root page table, it gives us 0. We're reading the value we'd give to the processor here. Running this program on Linux doesn't touch any RISC-V registers.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/table.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  -o ~/cppos-lab/lab/table
~/cppos-lab/lab/table
```

```text
free: 8/8
```

We once left out `test/poison.cpp` here, and the linker couldn't find `SetAccessible` or `Require`. If you see `undefined reference` too, check whether you compiled in the host test implementation. It also uses AddressSanitizer, so include `-fsanitize=address,undefined`. Don't compile this Linux program with the bare-metal options.

::: warning A free slot and a free page are different things
The `8/8` you see means all eight records are free. We haven't counted the page pool yet. Even if you shrink the table to two records, all 256 pages in the pool can still be free before we load any programs. If we change only the state when we reap a process later and forget to return the pages, looking at the process table alone won't catch that mistake.
:::

## How Much Memory an Empty Table Takes

Earlier we asked whether we'd taken a page from the pool. But if you asked us exactly how big the `Processes tasks` in `main` is, we really couldn't answer from `8/8` alone. This time we'll print both the object sizes and the number of pages left in the pool.

Open the `table.cpp` you just wrote and add the page pool header at the top. The `space.hpp` we're using pulls it in too, so it'll compile even if you leave this line out:

```cpp
#include "kernel/memory/pages.hpp"
```

Add these lines immediately after `Processes tasks;` in `main`, then recompile and run with the commands above:

```cpp
std::printf("Context=%zu Space=%zu Process=%zu Processes=%zu pages=%zu\n",
            sizeof(Context), sizeof(Space), sizeof(Process), sizeof(Processes),
            Pages::self().available());
```

```text
Context=264 Space=8 Process=304 Processes=2448 pages=256
free: 8/8
```

We're using Clang on x86-64 Linux. A different compiler might give you different sizes. Let's work with the results we have. Count through `trap.hpp`, treating each array element as one register wide. Including the slot for the kernel stack address, we reserve 32 slots up front. Add the `pc` after them and we have 33 values of type `uintptr_t`. Here each `uintptr_t` takes 8 bytes, so 33 times 8 gives exactly 264.

You might ask why we'd leave a slot for `x0` when its value is always zero. Look at the name of the first member of `Context`. We keep the kernel stack pointer there so we can still calculate the offsets of the general-purpose registers that follow by register number.

Let's work out the size of the larger `Process`. Our `long` takes 8 bytes, the state takes one, and there's a 16-byte name. Add those to `Space` and `Context` on a calculator. How come we only get 297? Try printing `alignof(Process)` in that `main` too and see what alignment the next `Process` in the array needs. In our layout each record has seven more bytes at the end. So for the process table we take 304 times 8, add the space for `cursor_` and `next_pid_`, and get exactly 2448 bytes.

The number that catches our eye here is the smallest one. `Space` takes just 8 bytes. Once we load several pages of a program into it, will its slot in the array have to fit several pages? Look at `root_` inside it. We keep the root page table pointer in the object and borrow the actual page tables and user data pages from the pool. However many pages we attach to it later, we don't need to move the registers saved next to it. In a moment you can print `sizeof(Process)` and `available()` before and after loading. Guess which number changes?

We might not think twice about a local object of over two thousand bytes in the `main` of a Linux program. But in the kernel we decide how much space to reserve for the boot stack in the linker script and startup code ourselves. If eight records don't seem enough and you're tempted to add two zeros to `kProcessCount`, work out the table size again too. We'll also prepare a temporary `Process` on the same kernel call path, and the loader needs stack space to parse ELF. There are 256 free pages in the pool. Does that mean our kernel stack has 256 pages to play with too?

Now take another look at `kPrograms[0].image`. Last time we only had `hello`. This time we'll put `worker` in the application list too, and the order will matter. Once we [find the program we want to run by name](./02-spawn.md), you can try running the same program twice to see if each run really gets a record of its own.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="Linux man-pages" title="getpid(2)" url="https://man7.org/linux/man-pages/man2/getpid.2.html" />
<ReferenceItem :id="2" author="MIT 6.1810" title="Lecture 11: Thread switching" url="https://pdos.csail.mit.edu/6.828/2023/lec/l-threads.txt" />
<ReferenceItem :id="3" author="Linux man-pages" title="proc_pid_exe(5)" url="https://man7.org/linux/man-pages/man5/proc_pid_exe.5.html" />
</ReferenceCard>
