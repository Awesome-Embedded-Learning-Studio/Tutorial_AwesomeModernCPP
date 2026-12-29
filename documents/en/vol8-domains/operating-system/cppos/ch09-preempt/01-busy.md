---
title: "A Hundred Million Iterations: How Long Does the Other Program Wait"
description: "We get busy and mark ready together on the Station 8 kernel, inspect the instructions in the loop, then add a single Yield to busy for comparison."
chapter: 9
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
  source: documents/vol8-domains/operating-system/cppos/ch09-preempt/01-busy.md
  source_hash: a71c6e903004d42451457e8b4260c100d6ca1111d3ea8b11ecac7a2dea8faa7f
  translated_at: '2026-12-29T06:12:37+00:00'
  engine: anthropic
  token_count: 3466
---

# A Hundred Million Iterations: How Long Does the Other Program Wait

When we [collected exit codes at Station 8](../ch08-wait/05-reap.md), we wrote this line:

```cpp
const long kHello = Spawn("hello");
```

If you read that as “run `hello`,” I have a follow-up question. By the time we get `kHello`, has `hello` executed its first instruction yet?

Follow `Spawn` to `Processes::spawn`. Just before returning, it called `publish` to set a slot in the process table to `kReady`, then gave the ID back to the caller. Now go back to the `kSpawn` case in `Kernel::system_call`. The parent is still `kRunning`. Last time, `hello` only got to run before the parent waited for it because we added a `Yield` ourselves afterwards.

So while the parent is still running, let's have it call the `Spawn` we just wrote one more time. Only once both children are ready will the parent wait for the first child it created. I'd like the first one to spend a little time computing, so we can see whether the one behind it gets to write a line to the serial console before the first one finishes.

## Mark the start and end of the loop

Open a Linux terminal and go back to the project you finished at Station 8. Run the original tests again. In particular, check that `wait: reaped once` is still there at the end. Last time we tried waiting for the wrong child. If you're still in `lab/wait-errors`, don't keep working in that experiment copy.

```bash
cd ~/cppos-lab/mine
pwd
cmake --build build-08 --target check
tail -n 6 build-08/kernel.elf.serial.log
```

Write this C++23 program in the new file. As with `worker` last time, the function we write is `Main`. The startup code that hands its return value to `Exit` is still in `boot/user.cpp`. Save when you're done.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    constexpr unsigned kIterations = 100'000'000;
    volatile unsigned  progress    = 0;
    Print("busy: begin\n");
    for (unsigned i = 0; i < kIterations; ++i) {
        progress = i + 1;
    }
    Print("busy: end\n");
    return progress == kIterations ? 0 : 1;
}
```

I deliberately didn't write an infinite loop. If the program could never get to the final `Print`, how could we tell from `busy: begin` alone whether the program was still computing or something was wrong with the kernel? Now we know `i` is `99'999'999` on the last iteration. Add 1 and write it back, and we have exactly a hundred million. If the final value we read from `progress` is wrong, we can even use the `Wait` we wrote at the last station to bring that error back.

You may think `progress` is a bit redundant. We write to the same variable all the way through, and each iteration immediately overwrites the previous value. Why not just assign a hundred million to it and be done? The trouble is, the compiler may think so too! We're compiling the RISC-V program with `-O2`. If we only care about the final value of an ordinary integer, we can't insist that the compiler keep all those earlier writes for us.

That's why I put `volatile` in front of `progress`. Under the C++23 rules for observable behavior, when we access a `volatile` object through an expression like this, the compiler can't just drop those earlier writes. Which register does it pick for the loop variable? How many writes does it arrange per trip around the loop? For that we need to look at the instructions it generates. We'll go looking in a moment. <RefLink :id="1" preview="What the C++ as-if rule requires for volatile accesses. We use C++23 here." />

::: warning
We're not using `volatile` to pass messages between processes. `progress` lives on the stack of `busy` itself. The other process has no need to know its value. When you write multithreaded programs later on, don't use this qualifier in place of synchronization between threads.
:::

## Who starts the two programs

Create `user/diagnostics/mark.cpp` too. We'll call our companion program `mark` so you can tell at a glance who's doing the printing on the serial console. It can print as soon as it enters `Main`. It doesn't need to wait for word from `busy`.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Print("mark: running\n");
    return 0;
}
```

If you follow the pattern of `parent` from last time, call `Wait` right after creating `busy`, then wait for the exit code before you create `mark`, we already know the result without running a thing. While `busy` is at work, even the name `mark` isn't in the process table yet. Where would we find a `mark` to run?

Let's write a separate `user/diagnostics/test.cpp` just for this experiment. Pay attention to the order of the two `Spawn` calls and the first `Wait` below.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    const long kBusy = Spawn("busy");
    if (kBusy < 0) {
        Print("test: cannot start busy\n");
        return 1;
    }
    const long kMark       = Spawn("mark");
    const long kBusyStatus = Wait(kBusy);
    if (kMark < 0 || Wait(kMark) != 0 || kBusyStatus != 0) {
        Print("test: child failed\n");
        return 1;
    }
    Print("test: both children exited\n");
    return 0;
}
```

Even if the second `Spawn` fails, we already have a live `busy`. So we wait for it to exit before we check `kMark`, saving its exit code in the `kBusyStatus` we just wrote. If `kMark` is negative, we don't need the `Wait(kMark)` that follows. If creation succeeded, we still need to wait for `mark` to exit and check that both exit codes are zero before we print the success message.

Here's an easy detail to misread. `Wait(kBusy)` only asks `test` to wait for `busy`. It has nothing to do with `mark` next door. Look at `Processes::wait`. It sets the caller's `waiting_for` to the child's ID, then changes the caller's `state` too. If `mark` exits before `busy`, the `kZombie` we used to keep an exit code at the last station will come in handy.

I'd like to keep the old checks for `37` and repeated waits. Open `user/diagnostics/parent.cpp`, add `run_child` below the include line, then call it at the end of `Main`. Here's the whole file after the edit. You don't have to retype the conditions for the first two waits.

```cpp
#include "user/runtime/runtime.hpp"

namespace {
bool run_child(const char* name, const char* args = "", long expected = 0) {
    const long kPid = Spawn(name, args);
    return kPid > 0 && Wait(kPid) == expected;
}
}

int Main([[maybe_unused]] const char* args) {
    constexpr long kChildStatus = 37;
    const long     kChild       = Spawn("worker", "child");
    if (kChild < 0 || Wait(kChild) != kChildStatus || Wait(kChild) != -1) {
        return 1;
    }
    Print("wait: status 37\n");
    const long kHello = Spawn("hello");
    if (kHello < 0 || Yield() != 0 || Wait(kHello) != 0 || Wait(kHello) != -1) {
        return 1;
    }
    Print("wait: reaped once\n");
    if (!run_child("test")) {
        return 1;
    }
    return 0;
}
```

Didn't I just say we shouldn't create one child and immediately wait for it? Why write a function that does exactly that? Look at the name we pass here. It's `test`. The only process `parent` waits for here is `test`. As for its two grandchildren, this time we'll let their own parent, `test`, wait for them. If you called `run_child("busy")` here and waited for it to return before calling `run_child("mark")`, once again we couldn't even create `mark` until `busy` had exited.

## Run the new programs on the Station 8 kernel

Open `cmake/rv64.cmake` and find the `foreach` in `cppos_image` that lists the user programs. Replace the list of files at the start of the loop with the following lines. Stop at `worker.cpp)`. Keep the loop body and the `endforeach()` that follows. Don't take the entire script from the reference project. It also lists a timer driver we haven't written yet.

```cmake
    foreach(source IN ITEMS
            user/diagnostics/busy.cpp
            user/commands/hello.cpp
            user/diagnostics/mark.cpp
            user/diagnostics/parent.cpp
            user/diagnostics/test.cpp
            user/diagnostics/worker.cpp)
```

The names are in alphabetical order. Look, `busy` even comes before `parent`. But the first program we run at boot is still `parent`. This list decides which files we compile as separate user programs, and therefore which names `find_image` can find. To work out the order of execution, we still need to look at what the kernel starts and who calls `Spawn` afterwards.

Create `build-09` in the terminal. I've written out the QEMU command here so we can put two sets of output side by side later. `-smp 1` gives the guest system just one hardware thread of execution. We'll call it one CPU for now. The `-icount` option follows our automated tests and makes simulated time advance with the number of instructions executed. We'll take a closer look when we [compare the two serial logs](./04-round-robin.md). <RefLink :id="2" preview="QEMU's -smp and -icount options." />

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tee build-09/coop.log
```

Here's the end of my serial output with the Station 8 kernel and these extra user programs.

```text
child: running
child: resumed
wait: status 37
hello from user
wait: reaped once
busy: begin
busy: end
mark: running
test: both children exited
all processes reaped, free pages: 256
```

Sure enough, `mark` didn't stir until `busy` had finished printing its second line. But `busy` called `Print` right at the start. Doesn't that enter the kernel too? Turn to `user/runtime/runtime.cpp`. The `Print` here passes the string to the kernel through `Write`.

Now open `kernel/core/dispatch.cpp`. Follow the `kWrite` case down. We wrote the number of bytes written back into `args.first`, but we never touched the process's `state`. Back in `run_slice`, the original process was still `kRunning`, so we called `RunUser` again with the original context.

If you see `wait: reaped once` but no `busy: begin` afterwards, let's look at the generated files. Open `build-09/kernel-programs/images.S` and look for `name_test` and `name_busy`. If even `test` is missing, `run_child` in `parent` has already failed, so of course we won't see `test` itself report an error. If you see `test: cannot start busy`, then `test` is already running. Start checking at the name `busy`.

## What actually runs a hundred million times

Disassemble `busy.elf` in the same terminal. We need the separate user program here. What's embedded in the kernel is a block of data, so you won't see this loop if you only look at the kernel's own code section.

```bash
llvm-objdump -d --no-show-raw-insn build-09/kernel-programs/busy.elf | tail -n 24
```

The loop Clang 23.1.7 generated for me takes up just the few lines below. With a different version of Clang, both the registers and instruction addresses may differ. Look for a branch to a lower address, then trace it back to where it lands.

```text
1009e:       sw      a0, 0x4(sp)
100a0:       addiw   a0, a0, 0x1
100a2:       bne     a0, a1, 0x1009e <.text+0x9e>
```

Start at `0x1009e`. `sw` writes the low four bytes of `a0` to the stack, then `addiw` increments the number in `a0`. At `bne`, as long as the numbers in `a0` and `a1` differ, the CPU goes back to the `sw` at the top of the loop to write again. You won't find an `ecall` in these lines, or even an instruction that calls another function. Who's going to call that perfectly good `Processes::next()` we wrote last time?

## What happens if we remove volatile

We just saw the backward branch. If we switch to a plain `unsigned`, will the compiler actually save us all that work? I don't want to guess. We have a working program right here, so let's try again with the very same compiler.

Make another directory under `lab`. We'll take just the source over this time. We still need the `busy.elf` we built in the original project for comparison. If you've used `busy-loop` before, remember to pick another name for the copy below.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/busy-loop && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/busy-loop/
cd ~/cppos-lab/lab/busy-loop
pwd
```

Find the line that defines `progress` and remove just the leading `volatile`. You should now have `unsigned progress = 0;`. Change nothing else. In particular, I've deliberately kept the line at the end that reads `progress` to check the result. If you remove that too, we'll be assigning to `progress` without ever reading it, and you might not even get through the build above.

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
llvm-objdump -d --no-show-raw-insn build-09/kernel-programs/busy.elf | tail -n 14
```

Work backwards from the `ret` near the end. On my build both `jalr` instructions jumped to `0x1002e`. Both of our original `Print` calls are still there, but there doesn't seem to be much room left between them for a loop.

```text
1008e:       jalr    -0x5c(ra) <.text+0x2e>
10092:       auipc   a0, 0x0
10096:       addi    a0, a0, 0x18
1009a:       auipc   ra, 0x0
1009e:       jalr    -0x6c(ra) <.text+0x2e>
100a2:       li      a0, 0x0
```

The first print returns to `0x10092`. We use `auipc` and `addi` to calculate the address of the other string and put it into `a0`. Next we call the print function again, and once it finishes, we put zero straight into `a0`. Even the final code comparing the two numbers is gone. Since every iteration writes `i + 1`, as long as the loop completes the number of iterations we wrote, `progress` has to be a hundred million.

If your instructions differ from mine, there's no need to switch compilers just to get rid of the loop. The question here is whether writing a hundred million iterations in the source lets us claim the CPU spent a hundred million iterations at work. On the strength of this one result alone, I wouldn't dare say so. Put `volatile` back in the copy, repeat the build and disassembly commands above, and see whether the original branch is back.

## Will waiting for mark let it run sooner

I'd like to try something that doesn't involve changing `busy`. Since `test` is waiting for `busy`, what if we have it wait for `mark` instead? Will the kernel give the parent's request special treatment? Stay in the copy we just made and open `user/diagnostics/test.cpp`. Replace everything from the line defining `kMark` through the closing brace of the `if` that prints `test: child failed`. Keep the success message that follows.

```cpp
    const long kMark       = Spawn("mark");
    const long kMarkStatus = kMark < 0 ? -1 : Wait(kMark);
    const long kBusyStatus = Wait(kBusy);
    if (kMarkStatus != 0 || kBusyStatus != 0) {
        Print("test: child failed\n");
        return 1;
    }
```

```bash
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 5
```

I still saw `busy: end` before `mark: running`. Look at the `if` that `next()` uses to choose a process. Where does it ever read the parent's `waiting_for`? It just looks for a ready process and returns when it gets to `busy`. Changing the wait target does change what happens to `busy` on exit. Since `test` still wants the result of `mark`, we can only keep the exit code of `busy` in the table for now. Once `mark` finishes and wakes `test`, the `Wait(kBusy)` right afterwards collects the zero we saved earlier.

If you're losing track of who's waiting for whom, write `test`, `busy`, and `mark` on a piece of paper. Draw an arrow from the process calling `Wait` to the process it's waiting for, and erase the arrow when we get the exit code. You'll notice that even though the arrows point in different directions in the two experiments, the order in which we create the children never changes.

If you'd like to try this again later, restore the wait order in the copy using the earlier `test.cpp` too. Now type `cd ~/cppos-lab/mine` to go back to the original project. You can check with `pwd` so we don't carry those changes over into the next experiments.

## Give up the CPU ourselves for once

At this point we already have two ways to get `mark` to print sooner. We could reverse the order in which we create the children, or reduce the loop count in `busy`. I don't want to do either, because we're trying to find out whether another ready program gets a chance to run once `busy` has started computing. Put `mark` first and it'll have exited by the time `busy` starts. Shorten the loop and at best `mark` waits a little less. It's still waiting for `busy` to exit.

Let's try the approach `worker` used at the last station. Open `user/runtime/runtime.cpp` again and look at the definition of `Yield`. How come it doesn't take a single argument? I deliberately left out a target process ID from the start. When we write `busy`, we don't even know whether `mark` was created successfully. Their parent knows that. As for which other ready processes can run, we already have a process table in the kernel. We can let the kernel find out for itself.

We'll also want to see whether `busy: end` appears. If all we see is the message from `mark` and the original program never comes back, all we know is that it gave up the CPU. Think about it. Wouldn't replacing `Yield` with `Exit(0)` let `mark` run too? But we'd have done only half of our hundred million iterations, and even the zero the parent got would have lost its original meaning. So we need to keep both prints, at the beginning and the end.

Open `user/diagnostics/busy.cpp` and find `progress = i + 1;` in the loop. Add the following lines immediately after that assignment, inside the loop braces. Then repeat the build and run commands below. We'll leave the original `coop.log` alone.

```cpp
        if (i == kIterations / 2) {
            Yield();
        }
```

```bash
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 5
```

```text
busy: begin
mark: running
busy: end
test: both children exited
all processes reaped, free pages: 256
```

Look at that. We haven't changed a single line of kernel code, and `mark` has made it in. Only because `busy` called `Yield` and voluntarily gave up the CPU did we get a chance to return to `next()` and find the ready process behind it. We call this original approach cooperative scheduling. If the running program won't yield the CPU, all we can do is wait for it to block or exit.

Remove the entire `if` we just added. Repeat the set of build and run commands above and see whether `mark` is back after `busy: end`. I'm asking you to undo the change for a reason. Next time we see `mark` in the middle, we really won't be able to tell from those lines alone who let it in. In the next article we'll [set a deadline ten milliseconds from now for the kernel](./02-deadline.md). When it arrives, `busy` will have to pause even if it never calls `Yield`.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="The as-if rule" url="https://en.cppreference.com/w/cpp/language/as_if.html" />
<ReferenceItem :id="2" author="QEMU Project" title="System Emulation: Invocation" url="https://www.qemu.org/docs/master/system/invocation.html" />
</ReferenceCard>
