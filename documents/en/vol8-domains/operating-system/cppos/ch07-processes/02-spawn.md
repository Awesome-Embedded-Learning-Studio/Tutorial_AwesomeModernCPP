---
title: "Finding a Program by Name and Giving the First Process ID 1"
description: "We pass a name and a startup argument separately to each process, try a failed load, then read different letters at the same address on two user stacks."
chapter: 7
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
  source: documents/vol8-domains/operating-system/cppos/ch07-processes/02-spawn.md
  source_hash: 10724c3d0c56e642de7735ad36d2fdcf80a6de15b934aac20d00f0acedeb5680
  translated_at: '2026-12-29T06:17:16+00:00'
  engine: anthropic
  token_count: 3607
---

# Finding a Program by Name and Giving the First Process ID 1

[We've written the process table](./01-process-table.md) and now we have eight free slots. But look again at `kPrograms[0]` from Station 6. Don't we already have a table? If we put `hello` first and `worker` right after it, couldn't we just give them one ID each and be done?

Let's try something a little trickier. This time we specifically don't want to run `hello` and `worker` once each. We want to run `worker` twice. How many times should we put `worker` in `kPrograms`?

## We Already Have hello

Don't we still have a `hello` handy? `worker` can wait. On Linux, go to the project from last time and keep the Station 6 build configuration for now. We'll make a separate build directory and have CMake compile just the user program. While we're at it, let's see what assembly it wrote for us.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-07 -G Ninja
cmake --build build-07 --target kernel_app_hello
cat build-07/kernel-programs/images.in
```

We'll look at `images.in` because CMake generates it when we configure the project. If you only build `hello`, you may not yet have the `images.S` that gets assembled for the kernel.

You'll find these lines at the end of `images.in`. We're still using the Station 6 configuration, so there are no more programs after `hello`:

```asm
kPrograms:
.quad name_hello, data_hello, end_hello - data_hello
.quad 0, 0, 0
```

Look back for `name_hello` and you'll see a zero-terminated string. The compiled ELF file starts at `data_hello`. Subtract the two labels to find out how big it is. Build these into the kernel and we can find them in memory at boot without waiting until we've written a filesystem. But if you want to know where the first run stopped or which stack the next run used, which entry in the table tells us that?

So we'll leave `kPrograms` in charge of just which programs are available to load. Once you find the one you want, call `spawn` twice with the same executable image. We have a separate `Processes` object to remember how far each run has got.

## Are You Looking for hello or hell

Enter the next two lines. We'll move some of the work that's been piling up in the boot entry point out of there. `Kernel` here is a C++ class we're writing ourselves, and the process table is its member `tasks_`. The object that manages the process table has to stay alive as we switch from one process to another.

```bash
mkdir -p kernel/core
```

```cpp
#pragma once

#include "kernel/process/process.hpp"

/** @brief One single-hart kernel owns all process slots. */
class Kernel {
public:
    /** @brief Start the initial program and run until every process has exited. */
    void run(const char* initial);

private:
    void system_call(Process& caller);
    void run_slice(Process& current);

    Processes tasks_;
};
```

Save the file, then create `kernel/core/dispatch.cpp`. We've listed the headers we'll need over the next few articles together here. You can stop at the closing brace of the anonymous namespace. We still need `extern "C"` on the declaration of `kPrograms` so the name matches the one in the assembly above.

```cpp
#include "kernel/core/dispatch.hpp"

#include <stdint.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process.hpp"
#include "kernel/process/process_config.h"
#include "kernel/process/program.hpp"

extern "C" const Program kPrograms[];

namespace {
/** @brief The boot image is a terminated table of immutable named programs. */
Image find_image(const char* name) {
    for (const auto* program = kPrograms; program->name; ++program) {
        const char* left  = program->name;
        const char* right = name;
        while (*left != '\0' && *left == *right) {
            ++left;
            ++right;
        }
        if (*left == *right) {
            return program->image;
        }
    }
    return {};
}
}
```

Let's walk through it with the `hello` we have. Suppose you pass in the name `hell`. The first four letters match, so both pointers advance together four times. Now `left` points to the letter `o`, but `right` already points to the terminating zero. We stop and compare them, find they differ, and have to check the next entry. Enter `hello2` and it's the other way around. The left side reaches the end with an extra `2` on the right, so we still can't give you `hello`.

Only when we actually pass `hello` and both sides reach the end together does that `if` let us take the executable image. Look closely at the outer `for`. We never told it how many entries the table has. The three zeros in the last line above come in handy now. When we reach the entry with a null name pointer, the loop ends. If we still haven't found the requested name, we return an empty `Image`, which the loader won't be able to load later either.

::: warning Where the name comes from
This time we'll write `"worker"` by hand in the kernel. `find_image` gets a string the kernel can read directly, so we can read `*right` here. If a user program supplies an address later, don't use it directly as `right`. We'll have to read the name into the kernel through the caller's address space and find the terminator within the allowed length.
:::

## Do We Issue a Process ID If We Run Out of Space Midway

We'll deliberately use an empty executable image for the first load and supply a real ELF file only on the second. We'd like the second attempt to still get ID 1, and we don't want you to find a process with a name but no user stack in the table. If we write the name and ID as soon as we find a free slot, we'll have to go back and erase them if anything goes wrong later. How did we handle this when we wrote `LoadUser`?

Look through `kernel/process/load.cpp`. Last time we tried the load in a local variable `pending` and only handed over the loaded address space once we had the user stack too. This time we'll take care of a little more on the outside, preparing the name and ID as well before touching the process table. Create `kernel/process/process.cpp`:

We'll use a temporary `ProcessBuilder` to prepare a process. We don't have to put it in a header for now.

```cpp
#include "kernel/process/process.hpp"

#include <stddef.h>
#include <stdint.h>

#include <limits>
#include <utility>

#include "kernel/process/elf.hpp"
#include "kernel/process/load.hpp"

namespace {
/** @brief Build privately. A failed step never publishes a partially initialized process. */
class ProcessBuilder {
public:
    explicit ProcessBuilder(long pid) : pending_{.pid = pid} {}

    ProcessBuilder& named(const char* name) {
        if (stage_ != Stage::kEmpty || !name || *name == '\0') {
            return reject();
        }
        for (size_t i = 0; i < sizeof(pending_.name); ++i) {
            pending_.name[i] = name[i];
            if (name[i] == '\0') {
                stage_ = Stage::kNamed;
                return *this;
            }
        }
        return reject();
    }
```

Don't rush to put the semicolon at the end of the class. We're using two kinds of state here. You'll see the definition of the other one under `private` in a moment. `State` in the process table tells us whether we can run this process. `stage_` only tells us how far we've got in preparing the temporary record. If we already failed to fill in the name, why go on to load the program?

We've left 16 bytes for the name. Give it 16 `x` characters and the loop finishes without seeing a terminating zero, so we have to reject it. Use one fewer `x` and the letters take the first 15 slots, leaving exactly enough room in the sixteenth for the terminating zero. We're counting bytes here. If you try Chinese names, don't just count characters on screen and assume they'll fit. Keep writing below `named`:

```cpp
    ProcessBuilder& load(Image image, const char* args) {
        if (stage_ != Stage::kNamed || !LoadUser(pending_.space, pending_.context, image, args)) {
            return reject();
        }
        stage_ = Stage::kLoaded;
        return *this;
    }

    [[nodiscard]] bool publish(Process& slot) {
        if (stage_ != Stage::kLoaded || slot.state != State::kFree) {
            return false;
        }
        slot       = std::move(pending_);
        slot.state = State::kReady;
        stage_     = Stage::kPublished;
        return true;
    }

private:
    enum class Stage : uint8_t {
        kEmpty,
        kNamed,
        kLoaded,
        kPublished,
        kRejected,
    };
    ProcessBuilder& reject() {
        stage_ = Stage::kRejected;
        return *this;
    }
    Process pending_;
    Stage   stage_ = Stage::kEmpty;
};
}
```

Look at the `||` in `load`. If setting the name failed, the left side is already true and we won't even call `LoadUser`. So why does `reject()` still return `*this`? We'll chain several member function calls in a moment. The later calls get the very same object, which remembers that something went wrong earlier, so `publish` won't put this process in the table either. <RefLink :id="1" preview="The built-in C++23 logical OR doesn't evaluate its right operand when the left operand is true." />

Take another look at `slot = std::move(pending_)`. We use a `std::unique_ptr` in `Space` to manage the root page table. If we could copy ownership of the root page table to two objects, wouldn't we have to give back the same page twice? Here `std::move` lets us select move assignment. It's the smart pointer in `Space` that actually takes over the page table during assignment. When the temporary object is destroyed, the `slot` in the table still owns the tree we just loaded. <RefLink :id="2" preview="std::move itself performs a cast. The receiving operation determines how the resource is actually transferred." />

Let's write `spawn` outside the anonymous namespace. Notice where we've put the two plus signs after `next_pid_`:

```cpp
long Processes::spawn(Image image, const char* name, const char* args) {
    if (next_pid_ == std::numeric_limits<long>::max()) {
        return -1;
    }
    for (auto& slot : slots_) {
        if (slot.state == State::kFree) {
            const bool kPublished =
                ProcessBuilder{next_pid_}.named(name).load(image, args).publish(slot);
            return kPublished ? next_pid_++ : -1;
        }
    }
    return -1;
}
```

On the first success we return 1, the value before the increment, and leave 2 for next time. If the table is full or something went wrong while we were preparing the name and executable image, you get `-1` either way. We also stop at the maximum value of `long` right at the start. Of course you won't get through that many calls in this little experiment, but we can't wait for a signed integer to overflow and then expect it to wrap around to a usable ID.

## Asking Two Processes for the Byte at the Same Address

Create a C++23 program for Linux called `twins.cpp` in `~/cppos-lab/lab/`:

We'll have it take the ELF path on the command line and read the entire file into `bytes` as a sequence of bytes. Notice that `bytes` must still be alive when we load the program, because `Image` stores only the address and length of the data.

```cpp
#include "kernel/process/process.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{in}, {});
    if (bytes.empty()) return 2;
    Image image{.data = bytes.data(), .size = bytes.size()};
    Processes tasks;
    std::printf("bad: %ld\n", tasks.spawn({}, "hello", ""));
    if (tasks.spawn(image, "hello", "A") != 1) return 3;
    if (tasks.spawn(image, "hello", "B") != 2) return 4;
    const auto& first = tasks.entries()[0];
    std::printf("pc=%#lx sp=%#lx free=%zu\n", first.context.pc, first.context.sp,
                Pages::self().available());
    for (const auto& p : tasks.entries()) {
        if (p.state != State::kReady) continue;
        char arg[2]{};
        if (!p.space.string(arg, p.context.sp, sizeof(arg))) return 5;
        std::printf("%ld %s %s\n", p.pid, p.name, arg);
    }
    const auto& a = tasks.entries()[0];
    const auto& b = tasks.entries()[1];
    std::printf("same sp: %d, same satp: %d\n", a.context.sp == b.context.sp,
                a.space.satp() == b.space.satp());
}
```

For now you can take the `std::istreambuf_iterator` line as a way to read a file. What we're interested in is that even the `data` pointer in the `image` we pass to `spawn` is the same on the second and third attempts. So when did the letters get written to the stack? Let's run it:

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/twins.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  kernel/process/{process,load,elf}.cpp -o ~/cppos-lab/lab/twins
~/cppos-lab/lab/twins build-07/kernel-programs/hello.elf
```

```text
bad: -1
pc=0x10000 sp=0x7fff80 free=236
1 hello A
2 hello B
same sp: 1, same satp: 0
```

We haven't even written `next()` yet. How did we get A and B? The little Linux program printed the lines above itself. You haven't even called `RunUser`. All we've done is load the programs. `map_stack` in `LoadUser` has already copied the argument and its terminating zero to the new stack and put that address into both `sp` and the `a0` we'll give the user.

Look at the last line. The two stack pointers really are equal. We got `0x7fff80` this time, exactly the 128 reserved bytes below the user address upper bound of `0x800000`. But when you read the strings above, you used `p.space.string`. The `p` on this iteration and the `p` on the next manage different page tables. Ask both about the same number and the first gives us `A`, while the second gives us `B`.

To get this wrong on purpose, find the line in the loop that calls `p.space.string`. Replace the entire line so we insist on using the first process's page table for both reads:

```cpp
if (!tasks.entries()[0].space.string(arg, p.context.sp, sizeof(arg))) return 5;
```

Leave everything else alone and recompile and run. Once you see `A` after the name on the second line too, remember to change the call back to `p.space.string`.

We had 236 free pages with both processes still in the table this time. Switch ELF files and the segment sizes may change, so the number of pages left may change too. We won't use 236 as a test condition. If you get back to the prompt without even the first line, type `echo $?` immediately. If you get 2, check the path to `hello.elf`. We return as soon as we can't read any bytes, before the kernel's loading code even gets involved.

## Can We Change the Process Name Once We've Found the Image

After all that fuss over names in `find_image`, would changing the name we use to create A in `twins.cpp` to `hello2` make the load fail? Let's drop the letters `hello` altogether. In `twins.cpp`, replace the lines from the one printing `bad:` through the line creating A with these three statements. Leave the line creating B alone.

```cpp
std::printf("name: %ld\n", tasks.spawn(image, "1234567890123456", "A"));
std::printf("args: %ld\n", tasks.spawn(image, "hello", nullptr));
if (tasks.spawn(image, "123456789012345", "A") != 1) return 3;
```

Recompile with the same commands. Here are the first two lines we got, along with two lines further down read from the user stacks:

```text
name: -1
args: -1
```

```text
1 123456789012345 A
2 hello B
```

On the first attempt the name is one byte too long, so `named` rejects it. On the second the name is fine, but `LoadUser` discovers that we haven't even given it the address of an argument string. Don't use `nullptr` to mean an empty string. Pass `""` for that, so we still have a terminating zero to read. On the third try the fifteen digits in the name fit, the argument can be copied, and to our surprise the load succeeds.

Scroll back to where we read `bytes` from the file. We passed the executable image directly to `spawn` without ever asking `find_image` to look up the name. The process table records the name the caller supplies, and the caller has to find the image itself. Only when we start processes from the kernel will we pass the name we used to find the image to `spawn` too. Restore these lines after the experiment, or you might read a string of digits next time and think you picked up the wrong ELF file.

## Plenty of Pages Left, Yet the Ninth Load Fails

We only return `-1` when creation fails. When you passed in an empty image earlier, of course you knew what was wrong. But if the same image loads the first few times and only fails on some later attempt, would you instinctively check how many pages the pool has left?

Let's try the `hello` we just used without changing the process table. Create `full.cpp` in `~/cppos-lab/lab/`:

The first few lines that read the ELF file are the same as before. We deliberately make even the name and argument identical for all nine loads and leave out the empty image we used to provoke an error earlier. Keep this file. We'll want it again in the last article.

```cpp
#include "kernel/process/process.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{in}, {});
    if (bytes.empty()) return 2;
    Image image{.data = bytes.data(), .size = bytes.size()};
    Processes tasks;
    for (int i = 0; i < 9; ++i) {
        const long pid = tasks.spawn(image, "hello", "A");
        std::printf("pid=%ld free=%zu\n", pid, Pages::self().available());
    }
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/full.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  kernel/process/{process,load,elf}.cpp -o ~/cppos-lab/lab/full
~/cppos-lab/lab/full build-07/kernel-programs/hello.elf
```

```text
pid=1 free=246
pid=2 free=236
pid=3 free=226
pid=4 free=216
pid=5 free=206
pid=6 free=196
pid=7 free=186
pid=8 free=176
pid=-1 free=176
```

Look at `pid` in the first eight lines. We can put the same name in the table every time. Even the argument is the same `A`, and nobody stops us to complain about a duplicate name. If we asked you now to find the process called `hello`, how would you know which one we wanted? Here's where the separate ID we issue for every successful creation comes in handy.

Circle the 176 on the last two lines. Let's read `spawn` again. Look up from `ProcessBuilder` and see what the enclosing `if` checks:

```cpp
if (slot.state == State::kFree) {
```

The processes in the first eight records are all waiting to run. We checked them one by one and not one slot was free. We never reached the line that constructs a temporary process, let alone asked the pool for a page. Only after the loop ends do we get to the `return -1` at the very bottom of the function. That's where the negative number on the ninth line came from.

You can also make this little experiment always try once more than the number of slots in the table. Change the start of the loop in `full.cpp` to this:

```cpp
for (int i = 0; i < process::kProcessCount + 1; ++i) {
```

If you add enough slots later, we really might run out of pages. How can we tell whether the table was full or we found a free slot but couldn't load the program? After the loop, walk `tasks.entries()` again and count the records still marked `kFree`. We'd expect zero here. Change the name you pass to `spawn` to an empty string and try again. How many slots will be left?

This time you won't even get ID 1. `named` rejects an empty name as soon as it sees it, so all nine attempts return `-1` and all eight slots stay free. Change the name back to `"hello"` after the experiment and restore the loop that tries nine times. We'll take out ID 1 in [the reaping experiment](./06-reap.md). Recompile and run `full.cpp` with the commands above to make sure the first eight IDs run from 1 to 8 and `pid=-1` only appears on line nine. That's the version we want to keep.

We haven't written exit yet. Are we just going to forget about those eighty pages we lent out? In this experiment `tasks` is local to `main`, so when we return normally from `main`, the `Space` objects in the process table are destroyed too. Once we actually boot the kernel, though, we can't end the other seven processes just to give back the first one's pages. When we get to reaping, we'll come back to this full array and free just one slot.

We've even issued the IDs now, but A and B are both still at their respective entry points. Once A starts running, how do we get it to yield the processor to B voluntarily? Let's [add a system call called Yield](./03-yield.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
<ReferenceItem :id="2" author="cppreference" title="std::move" url="https://en.cppreference.com/w/cpp/utility/move.html" />
</ReferenceCard>
