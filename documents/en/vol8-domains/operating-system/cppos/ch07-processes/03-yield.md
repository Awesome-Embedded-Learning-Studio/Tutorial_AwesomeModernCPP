---
title: "Calling Yield to Give Someone Else the Processor"
description: "We pass a user's Yield request to the kernel and use two simulated calls to inspect the saved return value, instruction address, and process state."
chapter: 7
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
  source: documents/vol8-domains/operating-system/cppos/ch07-processes/03-yield.md
  source_hash: acdeaef94a7f3cfd038deb693e9157efafbbeae79883b9fee24ab559a821e1c1
  translated_at: '2026-12-29T06:18:47+00:00'
  engine: anthropic
  token_count: 3108
---

# Calling Yield to Give Someone Else the Processor

[Last time](./02-spawn.md) we got both processes ready. We'd like A to write `A: running`, wait for B to say hello too, then take another turn to write its second line, `A: resumed`. How about tweaking the console write function from last time to switch processes after every print?

Hold off on that change. Let's count how many print calls it takes to write one line. The first letter is the argument we got from the user stack. The rest is a string written into the program. Suppose you write this in the user program:

```cpp
Print(args);
Print(": running\n");
```

Look at what's on the serial port after the first write. Just an `A`! If you let the other process in now and it writes a `B` too, by the time we come back to add the colon, you've got two letters crammed in before the very first colon. Besides, at the last station we limited the length of a single write. Give `Print` a long string and even that one `Print` may have to ask the kernel for help several times.

## Letting the Program Choose Where to Pause

Let's give the act of yielding the processor a function of its own and call it `Yield`. Call it after both `Print` calls have finished and we'll pause right there. When your turn comes around again, the user program sees an ordinary function return with a value of 0. When we write the user program, we don't have to worry about who the kernel let run in between or even whether there was another process to choose.

You'll also find a `sched_yield` in the Linux manual. We're borrowing just the idea of voluntarily yielding the processor. On Linux the thread's particular scheduling policy matters too. You can't put one `sched_yield` in each of two Linux programs and expect them to print in the order we'll get here. <RefLink :id="1" preview="The Linux manual explains how sched_yield relates to scheduling policy and notes that the same thread may be selected again." />

Back in the terminal, open `kernel/abi/syscall.hpp` and let's give user programs a way to ask to yield the processor. While we're here we'll reserve a number for `GetPid` too. Once the program resumes, it can ask the kernel, am I still the same process?

```bash
cd ~/cppos-lab/mine
```

Keep the header include and `#pragma once` at the top and extend the original `Call` enum as follows. The 2 in `kGetPid` is a request number. Don't confuse it with process number 2. Even if we let the first process ask, it still has to send request number 2.

```cpp
enum class Call : uintptr_t {
    kWrite   = 0,
    kExit    = 1,
    kGetPid  = 2,
    kYield   = 3,
    kInvalid = UINTPTR_MAX,
};
```

Open `user/runtime/runtime.hpp` and add two lines below the declaration of `Exit`. We don't need to pass a process ID from the user program. When the kernel gets the request, it already knows who was running.

```cpp
long GetPid();
long Yield();
```

Then open `user/runtime/runtime.cpp` and add these two functions immediately after the closing brace of `Exit`. Leave the original `Print` below them in place.

```cpp
long GetPid() {
    return rv64::Invoke(Call::kGetPid);
}

long Yield() {
    return rv64::Invoke(Call::kYield);
}
```

Look in `kernel/device/rv64/cpu.hpp`. The trailing parameters of `Invoke` all have default values, so we supplied just the request number. Now find the start of `kernel/device/rv64/cpu.S`. Here's the instruction that actually brings the user program to a stop:

```asm
EnvironmentCall:
    mv a7, a3
    li a6, 0
    ecall
    ret
```

When we call `EnvironmentCall` from C++, the request number is the fourth argument, so it goes into `a3`. By the time we reach `ecall`, the preceding `mv` has put it in `a7`. Read these lines of assembly again. They're identical to last time. Where do they say which process wants to yield the processor? Which line gives the address of the second process?

## Whose Return Value Do We Set

Look back at `boot/kernel.cpp` from Station 6. We had a very convenient line, `auto& args = context.args`. We only had one `context` then, so we couldn't possibly fill in the wrong one. Now if we're about to switch to B, where do we put the 0 that A's call to `Yield` should return?

Follow the request as it comes in. The CPU entered the kernel because of a user-mode `ecall`. The assembly has already saved the registers as they were then in A's `Context`. What C++ sees as `context.args.first` is `a0` at that moment. The next time we enter User mode, the assembly will reload the registers from the selected process's `Context`. Since A will get its values from its own `Context` when it runs again, all we need to do while we still have A in hand is change the `a0` it left us to 0. We can wait until later to decide when to load it back into the processor.

Open `kernel/core/dispatch.cpp` and find the anonymous namespace containing `find_image` from last time. Add the following member function after the namespace ends. We'll gather the request number checks from `run_image` here so we won't need two copies once we switch the boot entry point over.

```cpp
void Kernel::system_call(Process& caller) {
    auto&               args      = caller.context.args;
    constexpr uintptr_t kExitMask = UINT8_MAX;
    caller.context.pc += rv64::kEcallBytes;
    switch (args.call) {
    case Call::kExit:
        Require((args.first & kExitMask) == 0, "worker failed");
        tasks_.finish(caller);
        return;
    case Call::kWrite:
        args.first = WriteConsole(caller.space, args.first, args.second);
        return;
    case Call::kGetPid:
        args.first = caller.pid;
        return;
    case Call::kYield:
        args.first   = 0;
        caller.state = State::kReady;
        return;
    case Call::kInvalid:
        break;
    }
    args.first = UINTPTR_MAX;
}
```

The one character we're most likely to leave out here is the `&` in `auto&`. Write `auto args` and you've copied an `Arguments` into a local variable. We put 0 in that local variable, but it's gone when the function returns and the old value is still in `caller.context`. Trickier still, `Yield` doesn't really take any arguments, and our `Invoke` defaults the first argument to 0. Looking at just this call, how could you tell who actually wrote that zero?

Look at the `kWrite` branch too. We use `caller.space` there. We need to look up the address the user supplies in that user's own address space. Remember how we read strings with two equal stack pointers? Switch to B's address space too early and the address check might pass, but you'd read somebody else's letter.

If the user asks for a process ID, we take `pid` straight from the caller's record. Notice that neither `kWrite` nor `kGetPid` touches `state`. Only at `kYield` do we take the extra step of changing the running caller back to ready. Don't mark it as a free slot. A hasn't said its second line yet. We're only pausing it for a while, so we still need to keep its stack pages.

Only `Exit` really ends this run. To tell whether the user program reported an error, we use `UINT8_MAX`, a mask with all eight low bits set to 1, to take the low eight bits of the exit status and compare them with 0. For now just remember that if the user program returns 1, we'll reach `worker failed`. We'll fill in `finish` to reap the process when we get to exit. For an unrecognized call number, we write back `UINTPTR_MAX`, keeping our convention from last time where the user side sees `-1`.

## When to Add Those Four Bytes

When we select A again, which instruction should it resume at? Look back at the start of `system_call`. We've already changed `pc` before we even ask what it wants:

```cpp
caller.context.pc += rv64::kEcallBytes;
```

When RISC-V handles this exception, the `sepc` it leaves us points to the `ecall` that caused the exception. Our assembly saved it in `pc`. The user program hasn't executed the `ret` immediately after it yet. So we have to skip the four-byte `ecall` and set the next execution address to that of `ret`. Wait until we've picked the next process to add those four bytes and we might already be holding B on its very first run. Add 4 to B, and A is still sitting on its original `ecall` while B skips four bytes past its entry point. <RefLink :id="2" preview="When ECALL raises an exception, the receiving privilege level saves the address of ECALL itself." />

::: warning We still have to check why we entered the kernel
Don't just add 4 every time `RunUser` returns. We only call `system_call` once we've confirmed a user-mode `ecall` as the cause. When we get a timer interrupt later, there won't be a completed `ecall` to skip. Even among the instructions in user programs, the RV64IMAC we're using has two-byte compressed instructions too.
:::

## Seeing the Prepared Return Value Without Starting QEMU

Let's test that `&` specifically. This time we'll deliberately put an unrelated 99 in the saved `a0`, then pretend the user program asked for its own ID and immediately asked to yield the processor. Create `yield.cpp` in `~/cppos-lab/lab/` and put the following program in it. Don't add it to the kernel's CMake configuration.

```cpp
#include "kernel/core/dispatch.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
#include <cstdio>
#include <cstdlib>

void Processes::finish(Process&) { std::abort(); }
long WriteConsole(const Space&, uintptr_t, size_t) { std::abort(); }

void Kernel::run(const char*) {
    Process a{};
    a.pid = 1;
    a.state = State::kRunning;
    a.context.pc = 0x2000;
    a.context.args.first = 99;
    a.context.args.call = Call::kGetPid;
    system_call(a);
    std::printf("running=%d pc=%#lx a0=%lu\n", a.state == State::kRunning,
                a.context.pc, a.context.args.first);
    a.context.args.call = Call::kYield;
    system_call(a);
    std::printf("ready=%d pc=%#lx a0=%lu\n", a.state == State::kReady,
                a.context.pc, a.context.args.first);
}

int main() {
    Kernel{}.run("");
}
```

We'll borrow `Kernel::run`, which we haven't implemented in the project yet. That way we can call the private `system_call` from a member function without making it public. We picked `0x2000` as a test number. We haven't actually put two instructions at that address. Look at the two calls to `abort` at the start. We're neither exiting nor printing text from the user this time, so no one should call `finish` or `WriteConsole`. We've temporarily given each an implementation that aborts on the spot if we take the wrong branch.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/yield.cpp kernel/core/dispatch.cpp \
  kernel/memory/{pages,space}.cpp test/poison.cpp -o ~/cppos-lab/lab/yield
~/cppos-lab/lab/yield
```

```text
running=1 pc=0x2004 a0=1
ready=1 pc=0x2008 a0=0
```

The 1s on the first line have two meanings. At the far left we're asking whether the process is still running, and the printed 1 says the condition is true. Only the 1 at the far right is the ID that `GetPid` returned. On the second line we ask a different question: is it ready now? This time the state has changed correctly too, and we've left ourselves a 0 in the register. Try changing `a.pid` to 17 only in the experiment file, then recompile and see which 1 changes with it.

## Deliberately Making a Copy Instead of a Reference

We said earlier we might not notice a missing `&`. This time leave the kernel we're writing alone and save a separate copy of the current handler in the experiment directory. When we recompile we'll change just one source filename in the command and give the resulting program another name, so you can run the two versions back to back.

```bash
cd ~/cppos-lab/mine
cp kernel/core/dispatch.cpp ~/cppos-lab/lab/by-value.cpp
```

Use `Ctrl+W` to search for `caller.context.args`. On the left of the equals sign, remove just the `&` after `auto`. Don't change the function parameter `Process& caller` too. We still need it to modify the process record directly. Save and compile as follows:

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/yield.cpp ~/cppos-lab/lab/by-value.cpp \
  kernel/memory/{pages,space}.cpp test/poison.cpp -o ~/cppos-lab/lab/by-value
~/cppos-lab/lab/by-value
```

```text
running=1 pc=0x2004 a0=99
ready=1 pc=0x2008 a0=99
```

Put the two sets of results side by side. The states on the left are right, the instruction addresses in the middle are right, yet both numbers on the right have become 99. Look at the left sides of the assignments. We use `caller.context.pc` to change the instruction address and `caller.state` to change the state. Both statements still follow `caller` to the original object. Only the assignments to the return value took a different route and wrote to the local `args`. If you printed `args.first` in the kernel immediately after assigning to it, you'd even see the correct value. But we want to know what we'll still be able to read when we restore the registers after the function returns. That's why we put the printing outside the function.

You can make the experiment look even more like the moment the user program comes in. Change 99 in `yield.cpp` to 0 and recompile the faulty version. Doesn't the second line look right again? We haven't fixed anything. The return value we wrote to the wrong place just happens to equal the original value. Once you've restored `yield.cpp`, leave the faulty `by-value.cpp` in the experiment directory. Our actual project will still compile `kernel/core/dispatch.cpp`.

Look in `yield.cpp`. We put that 99 in `a.context.args.first`. Is that actually `a0` in the processor right now? We're using an ordinary C++ object on Linux. Even its address has nothing to do with the kernel we'll run in QEMU later. Think of this experiment as calling just the C++ function in the middle after the assembly has saved the registers for us. It can tell us if we changed the right value in memory. To know whether the assembly reloads it from the same position, we still have to let a user program actually use the result.

## Trying a Switch After Every Print for Real

Earlier we wondered if the letters would get jammed together if we treated printing as an opportunity to yield the processor. Our host experiment deliberately doesn't even implement `WriteConsole`, so of course we can't use it to check. We tried it with the working kernel from Station 7. Once you [have a separate copy for experiments](./06-reap.md), you can make the same change.

Open `kernel/core/dispatch.cpp` in the copy. Find the `kWrite` branch and set the caller back to ready as soon as `WriteConsole` returns. Leave the original lines for `kYield` alone.

```cpp
case Call::kWrite:
    args.first = WriteConsole(caller.space, args.first, args.second);
    caller.state = State::kReady;
    return;
```

Run again in the copy. We got a few rather odd lines:

```bash
cmake --build build-07 --target run
```

```text
AB: running
: running
AB: resumed
: resumed
all processes reaped, free pages: 256
```

Cover the B on the first line with your hand. Doesn't the rest spell out just what A meant to write? To see how B got in there, let's slow things down a little. When A calls `Print(args)`, the kernel gets one byte, writes it, and sets A back to ready. Once B gets the processor it writes one byte from its own argument too. Neither process got the wrong argument, and the kernel didn't miss either one's letter.

But the first string A gave us didn't include a newline. When A comes back to call its second `Print`, there are already two letters before the colon. By the time B wants to add its own second half, A's newline has already made it start on a new line. Even if every `Write` finishes the whole block before yielding, that doesn't guarantee no one else gets in between consecutive calls to `Write`. If you want to use this approach to keep lines of output from interfering with one another, think about how to give the kernel all the bytes that belong together in one call.

We only added a state change to an ordinary `Write` here. The original `Yield` still yields the processor as usual, so don't compare this output with the original boot test. When you're done, remove just the line you added to `kWrite` in the copy. Don't remove the identical line in `kYield` too.

If you come back to recompile the simulated calls after the fourth article, the linker may report a multiple definition of `Kernel::run`. We'll be writing its real implementation later, so this little experiment only fits the project as it stands now. Just keep the `~/cppos-lab/lab/yield` you've built this time. We'll continue checking with a real user program later.

Look again at the simulated program we wrote in the terminal. We only created A, and it still changed its state back to ready. If we put just A in the process table too, whose turn comes next? Let's have `cursor_` [go once around the free slots](./04-round-robin.md) and see whether it can still find the A that just yielded the processor.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="Linux man-pages" title="sched_yield(2)" url="https://man7.org/linux/man-pages/man2/sched_yield.2.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
</ReferenceCard>
