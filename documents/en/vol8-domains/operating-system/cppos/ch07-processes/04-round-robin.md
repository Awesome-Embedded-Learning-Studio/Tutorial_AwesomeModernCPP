---
title: "Round-Robin Scheduling: Switching Registers and Page Tables"
description: "We test how far round-robin scheduling searches on the host, then connect two loops to RunUser and see whose context we save on a switch."
chapter: 7
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch07-processes/04-round-robin.md
  source_hash: c59fe7f210c4a2cb22e20886de8cc9416417e67d1e50681c4b678ba3cdaf5690
  translated_at: '2026-12-29T06:23:52+00:00'
  engine: anthropic
  token_count: 3215
---

# Round-Robin Scheduling: Switching Registers and Page Tables

In [the last experiment](./03-yield.md) we got A to stop voluntarily and deliberately set it back to `kReady` afterward. Now you want to run B, but open the table and there's A ahead of B, with both ready. What if we searched from the beginning for a ready record, just as we did for a free slot, and ran the first one we found?

We'd rather start with the second entry this time. Otherwise A cheerfully yields every single time, we look at the first entry every single time, and who's there? You again!

## Where to Start Looking Next Time

Go back to `mine` in the terminal and open `kernel/process/process.cpp`. We'll put `next()` below the `Processes::spawn` we wrote earlier.

```bash
cd ~/cppos-lab/mine
```

```cpp
Process* Processes::next() {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto& slot = slots_[cursor_];
        cursor_    = (cursor_ + 1) % slots_.size();
        if (slot.state == State::kReady) {
            slot.state = State::kRunning;
            return &slot;
        }
    }
    return nullptr;
}
```

We left a `cursor_` in `Processes` with an initial value of 0. Write 0 on a piece of paper and point a finger at entry 0 in the array. After `auto& slot = slots_[cursor_]`, we call the record under your finger `slot`. Now change the number on the paper to 1. Did your finger move with it? No. `slot` still refers to entry 0. If it's ready, we mark it running and return its address. Only next time do we look at the 1 we wrote down.

If you move the statement updating `cursor_` after the `if`, finding A takes us straight out of the function via `return`. When would we get to update it? That's why we'd rather do this before checking the state. What we keep is where to start looking next time. We advance even when we find a free slot.

You might still ask why we need `cursor_` when we already have the loop variable `i`. Try it when B stops. We last looked at index 1, so next time we start at 2. There are six free entries after B. We have to check 2 through 7. Advance one more step and 8 modulo the table length of 8 gives 0, taking us back to the first entry. But that's only the seventh position we've checked on this call! `cursor_` remembers where the next call to `next()` should start looking, while `i` only counts how many entries we've checked this time.

## Taking Turns with Our Two Processes

Remember `twins.cpp`, which we used to read two user stacks? Let's replace the loop that reads the stacks at the end and see who gets selected five times in a row. You can save a copy before editing. We've included the entire experiment below too, in case you added other print statements last time and can't find the spot.

```bash
cd ~/cppos-lab/mine
```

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
    for (int i = 0; i < 5; ++i) {
        auto* p = tasks.next();
        if (!p) return 6;
        std::printf("%ld ", p->pid);
        p->state = State::kReady;
    }
    std::puts("");
}
```

Look at `p->state = State::kReady`. It only imitates the state change that `Yield` made last time. We're still running C++23 on Linux here, without executing an RV64 `ecall`. Remove that line and the process `next()` picks will stay `kRunning`. Our real kernel won't leave a running process in the table like that. You'll see why when we look at the inner and outer loops in a moment.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/round.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  kernel/process/{process,load,elf}.cpp -o ~/cppos-lab/lab/round
~/cppos-lab/lab/round build-07/kernel-programs/hello.elf
```

```text
bad: -1
1 2 1 2 1
```

Even if you've opened a new terminal, you don't need to reconfigure as long as `hello.elf` is still under `build-07`. If `echo $?` gives you 2, go back to the start of [the loading experiment](./02-spawn.md) and rebuild `kernel_app_hello` with the commands that specify the header directory. Don't accidentally pick up `build-07/kernel.elf` here. We're loading a user program.

The next run is even more worth trying. Find the entire line that creates B and add `//` at the start to comment out the line containing `"B"`. Enter the compile and run commands above again. What do you think? Once A has yielded the processor, can it find itself again?

```text
bad: -1
1 1 1 1 1
```

We picked index 0 the first time, so the second search starts at index 1. We have to look through all the free slots from 1 to 7 and only see index 0 again on the eighth check. If you thought a process shouldn't select itself and used `slots_.size() - 1` as the upper bound, this program would return 6 early. But A really does still have work to do. If no other process can run, let's just let it carry on.

Restore the line creating B. In the loop, replace the lines from `if (!p)` through the state change with the following, leaving everything else alone. We'll deliberately misuse `next()`, whose job was just to pick someone, to see exactly what it guarantees.

```cpp
if (!p) { std::puts("none"); return 0; }
std::printf("%ld ", p->pid);
if (i == 0) p->state = State::kReady;
```

Keep just one `printf`. Here's the line we got after recompiling:

```text
1 2 1 none
```

First we picked ID 1 and set it back to ready. The second time we picked ID 2 but left it running. The third time ID 1 stayed running too. Then `next()` went all the way around and couldn't find anyone at all. Don't take that to mean both processes have ended. We didn't have either one exit! We're only simulating this with a table, so by asking `next()` twice in succession we can get the odd sight of two entries running at once. In the actual single-core kernel, we have to wait until the current process finishes or voluntarily yields before we can pick the next one.

Restore the three lines we just changed in `round.cpp`. Set each process back to ready after we pick it. Once you've recompiled and run again, see if the five IDs are back in the order `1 2 1 2 1`:

```cpp
if (!p) return 6;
std::printf("%ld ", p->pid);
p->state = State::kReady;
```

## Does Every Trip into the Kernel Mean a Process Switch

Open `kernel/core/dispatch.cpp` and continue after the `system_call` we wrote last time. We'll wrap another loop around it and write the inner one first. To make the closing braces easy to check, both blocks below are complete member functions. We'll add the checks at the end of the second function once we've implemented reaping.

```cpp
void Kernel::run_slice(Process& current) {
    while (current.state == State::kRunning) {
        const auto kTrap = RunUser(&current.context, current.space.satp());
        Require(kTrap.cause == rv64::kUserEcall, "unexpected user trap");
        system_call(current);
    }
}
```

Once we pick A we enter `run_slice`. Here `current` refers to A until the function returns. Even when `RunUser` returns, don't rush out to find B. We need to check why we entered the kernel. Only a user-mode `ecall` goes to `system_call`. If the user asks for its ID, we fill that in, come back, and find `current.state` still at `kRunning`. So we need to enter User mode again with the same `current`. If it writes twice, we make two more round trips just like that.

When do we leave this `while`? Look back at the `kYield` branch from last time. It sets the state to `kReady`. When `system_call` returns, we compare it with `kRunning` again. This time they differ, so `run_slice` returns too. Here's what's waiting for it outside:

```cpp
void Kernel::run(const char* initial) {
    const auto kImage = find_image(initial);
    Require(tasks_.spawn(kImage, initial, "A") == process::kInitPid, "first worker");
    Require(tasks_.spawn(kImage, initial, "B") > process::kInitPid, "second worker");
    while (auto* current = tasks_.next()) {
        run_slice(*current);
    }
}
```

Notice that we looked up the name only once this time. We don't ask `next()` for the first time until both calls to `spawn` succeed. If the user program stops right where it asks for its process ID, follow the inner `while` we just wrote. If it keeps running where it should have yielded, check whether `system_call` really changed the entry in the table. In particular, make sure you're modifying the record through `Process&`, not a temporary copy.

Click Next in the diagram below and pause at “A calls Yield.” Look at the state of each process and guess who'll be picked next. The diagram leaves out `Write` and `GetPid`, which don't switch processes. What you see is the table after each step, regardless of how much processor time it took.

<CpposTaskWalk scene="yield" />

When you reach “B calls Yield,” A and B are both ready again, just as they were right after we created them. But when we pick A this time, why doesn't it say `running` again?

## How the Processor Knows Which Table Entry We Picked

Go back to the inner loop in `run_slice`. Here's something interesting. To run A the first time and to resume it later, we use the very same line:

```cpp
const auto kTrap = RunUser(&current.context, current.space.satp());
```

Just look at `pc` to find the difference. On the first run the loader filled `pc` with the ELF entry point. Once A has yielded the processor, we've already moved `pc` past `ecall`. We haven't called `LoadUser` again. The context we saved is still right where we left it.

Open `kernel/device/rv64/trap.S` now and read down from the first line of `from_user`. Coming back from User mode, we retrieve the `Context` address we left in `sscratch` and store the general-purpose register values there. Only once we've recorded `sepc` too do we set `satp` to 0. Next you'll see `sfence.vma`. Further down we recover the kernel stack pointer and go back to the C++ code above. By the time we pick B in the kernel, the processor is no longer using A's page table.

Scroll back up to `RunUser`. Next time we pass B's `Context` and its own `satp`. We write B's `pc` to `sepc` and enable address translation with B's page table. Look, there's that `sfence.vma` again right afterward. We're not using different address space IDs here to distinguish old translations. Rewriting `satp` alone doesn't guarantee the processor will discard the address translations it cached earlier. Think of those two equal `sp` values last time. If we kept using A's translation, B's stack writes would end up in someone else's stack. <RefLink :id="1" preview="Writing satp alone doesn't guarantee invalidation of cached address translations. The specification defines SFENCE.VMA separately." />

Once we've loaded the registers from B's record too, we execute `sret`. Only then does the processor follow the `sepc` we just wrote to run the user program. If you've seen xv6 before, you might go looking for assembly specifically to switch from A's kernel stack to B's. Here we return from a C++ function after handling a request. We don't keep a half-finished chain of kernel calls for each process. Compare the two by all means, but don't transplant the switch function from a different kernel directly into ours. <RefLink :id="2" preview="Thread switching in xv6 also involves each process's kernel thread and the scheduler thread." />

## Counting Process Switches and Trips into the Kernel

Here's something to try yourself. Once we've got `worker` running in the last article of Station 7, we'll do this in the new copy we make for [the reaping experiment](./06-reap.md). For now, don't put debugging output in `mine`. Scroll up to the outer `while` in `Kernel::run`. If we add print statements only at the call to `run_slice(*current)`, will we see every system call from each process?

Try writing down the numbers we need on paper. When we first pick A and B, where should their `pc` values point? Once A has voluntarily yielded and B has yielded too, will the two `pc` values be equal when we pick them again? Last time you saw the two processes have equal stack pointers. If the instruction addresses are equal too, does that mean we can't tell the processes apart?

Once the copy is ready, go into it and open `kernel/core/dispatch.cpp`. We'll replace just the `while` in `Kernel::run`, keeping the reaping checks after the loop. We'll use the `Decimal` we wrote earlier to print, so notice that the addresses are decimal this time.

```cpp
while (auto* current = tasks_.next()) {
    Print("select ");
    Decimal(current->pid);
    Print(" pc=");
    Decimal(current->context.pc);
    Print("\n");
    run_slice(*current);
}
```

Run the ordinary kernel in the copy:

```bash
cmake --build build-07 --target run
```

```text
select 1 pc=65536
A: running
select 2 pc=65536
B: running
select 1 pc=65692
A: resumed
select 2 pc=65692
B: resumed
all processes reaped, free pages: 256
```

Compare the first and fifth lines. The first time ID 1 starts at 65536. The next time it's at 65692. Have Bash convert both addresses to hexadecimal:

```bash
printf '0x%x\n' 65536 65692
```

Look for the resulting `0x10000` and `0x1009c` in the next article's disassembly and you'll know whether we started over from the beginning. If your addresses differ from ours, compare against the very same `worker.elf` you built.

It's easy enough to see why the first two selections give equal addresses. We loaded the same program, after all. What about the next two? Both processes reached the same place to yield the processor, so we left them with the same numeric address for the next instruction. But look at the letters each prints afterward. Each still has its own original letter. Try identifying processes by `pc` and you'd already get the first two selections wrong. We still have to look at the IDs in the table.

Now count the occurrences of `select` on the serial port. We picked a process four times in all. But just to write the first line A called `Print` twice, never mind asking for its ID and yielding the processor. Let's print the call number every time we enter the kernel too and see which request wrote which characters.

Restore the outer loop to its original form with just the call to `run_slice` in the body. Then go inside `run_slice`. After `Require` confirms a user-mode `ecall`, insert the following lines before `system_call(current)`. We deliberately haven't put a newline in the kernel output. Save and run the same `run` command again.

```cpp
Print("[");
Decimal(current.pid);
Print(":");
Decimal(static_cast<uintptr_t>(current.context.args.call));
Print("]");
```

```text
[1:2][1:0]A[1:0]: running
[1:3][2:2][2:0]B[2:0]: running
[2:3][1:2][1:0]A[1:0]: resumed
[1:1][2:2][2:0]B[2:0]: resumed
[2:1]all processes reaped, free pages: 256
```

Follow the numbers to the left of the colons in brackets. The process ID stays at 1 throughout the first line. We entered the kernel three times. The opening `[1:2]` is A asking for its ID, and the `[1:0]` right after that writes the letter A. Before we even get to print the colon, the kernel has printed the call number of the next `Write` too. The `: running` after that comes from the second `Write`. We came back to the kernel from `RunUser` three times, but the outer `next` hasn't been called again even once. If you counted every system call as a process switch, this line would be hard to explain.

So why does the second line still start with 1? Look at the new 3 on the right. That's A voluntarily yielding the processor. Only the `[2:2]` right after that is B asking for its ID. On the third line we see `[2:3]` followed by `[1:2]`. A asked again when it came back. If you're wondering why A didn't call `Yield` all over again, that 4 we added to `pc` last time has just come into play.

Find `[1:1]` on the fourth line too. The 1 on the left is the process ID. The 1 on the right says it's asking to exit. We haven't written those two statements that return the address space on exit yet. Only once you've connected them and B has exited too will you see the kernel itself print the free page count at the end.

The numbers we added interrupted the user's greetings, so the old serial test may not pass. Once you've finished both printing experiments, make sure the terminal is still in the copy of the kernel under `lab`, then get the original `dispatch.cpp` back from `mine`:

```bash
cp ~/cppos-lab/mine/kernel/core/dispatch.cpp kernel/core/
```

::: warning What if A refuses to yield
However carefully you write `next`, if A keeps doing its own calculations in User mode, we'll never get a chance to call it. Even if A keeps entering the kernel to ask for printing, as long as it stays running after every request, we can't leave the inner loop. There's no code yet to let a timer decide for it when time runs out. Whether B gets a turn still depends on A being willing to yield the processor. We call this cooperative scheduling.
:::

We've now written both loops in `mine` and can keep using the original assembly. Next let's write [a worker that yields voluntarily](./05-worker.md) and see where the compiler keeps the first process ID between the two calls that ask for it.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: sepc, satp and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="2" author="MIT 6.1810" title="Lecture 11: Thread switching" url="https://pdos.csail.mit.edu/6.828/2023/lec/l-threads.txt" />
</ReferenceCard>
