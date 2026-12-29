---
title: "Terminating the Faulting Process: Where the Shell Gets 141"
description: "We reuse the existing process exit logic to clean up a faulting process, encode the page fault cause in its exit status, and check what happens both when the parent is already waiting and when it hasn't had a chance to wait yet."
chapter: 13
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
  source: documents/vol8-domains/operating-system/cppos/ch13-isolation/04-status.md
  source_hash: daea4b546a0b6308d42414d891b6c0901082bbf1562139b579eab7968667c8fc
  translated_at: '2026-12-29T06:25:42+00:00'
  engine: anthropic
  token_count: 2220
---

# Terminating the Faulting Process: Where the Shell Gets 141

Last time, `fault` tried to read an address it had no business reading, and we shut down the whole emulator. You may already have found the temporary `Require(false, "unexpected user trap");` I put in `kernel/core/dispatch.cpp`. If we delete it and leave just the `return;` below it, will we be back at `cppos>`?

Let's go back up one level to the caller. Once `run_slice` returns, `Kernel::run` has to pick a `kReady` process to run next. But `fault` is still `kRunning`. If the shell is already waiting for it to exit and `init` is waiting for the shell, who are you going to pick? We can't even find a process waiting for serial input, because the shell won't read the next line until `Wait` returns.

At this point our current scheduling loop will get to the check for whether all the processes have been reaped, and of course it won't pass. Take another look at that `return`. It returned from our C++ function without changing the state of a single process in the process table.

## Can We Resume at the Next Instruction

Open a Linux terminal and go back to your C++23 project. Let's look at how we handle an ordinary system call alongside the fault we just saw.

```bash
cd ~/cppos-lab/mine
grep -nE 'context.pc|kExitMask|tasks_.finish|unexpected user trap' kernel/core/dispatch.cpp
grep -nE 'waiting_for|space.reset|kZombie' kernel/process/process.cpp
```

When you find `caller.context.pc += rv64::kEcallBytes;`, do you remember why we added 4 to `pc`? Once the system call is done, the user program needs to skip over the `ecall` it just executed to keep going. Couldn't we let `fault` skip over that `ld` the same way and carry on?

When we wrote `ecall`, the user program and kernel agreed from the outset that the kernel would do the work and then resume at the next instruction. But what about a load that never got its data? Where will the value it was supposed to supply for the next calculation come from? Last time we happened to throw that value away in `zero`. In an ordinary program, the code that follows might be counting on it for the length of an array. And for an `sb` that couldn't complete its store, moving `pc` somewhere else won't write the missing byte either.

Besides, look at [the disassembly of fault in the second article](./02-fault.md). The `ld` at `0x1007e` is four bytes away from the `ret` at `0x10082`. Now how far is that `ret` from the `sb` at `0x10084`? Just two bytes! We've been compiling for an instruction set that includes the compressed instruction extension since Station 1. We know `ecall` is four bytes long, but we can't use its length for just any instruction that faults. <RefLink :id="1" preview="The RISC-V compressed instruction extension allows 16-bit and 32-bit instructions to be interleaved." />

You may also have heard of operating systems that, on an access to a page that isn't ready yet, wait for the data to arrive, set up the mapping, then go back and retry the original instruction. That requires some way to tell that the address should be accessible and the page just happens to be absent for now. Of the three accesses we tried last time, which one should the kernel grant the missing permissions for? If we gave user programs permission to read kernel code, we'd undo the very restriction we worked so hard to put in place. Here I've opted to terminate the ordinary user process that made the access.

## Letting the Parent Know What Happened to Its Child

The `Wait` we've been using returns a `long`. A `-1` tells the caller it couldn't wait for a valid child. Now suppose the child really was created and ran, but something went wrong halfway through. Should we still return `-1`? Look at `run_child` in `user/system/shell.cpp`. If we did that, the user would see `wait failed` and wouldn't even be able to tell whether the wait produced a result from the child.

I'd still like `Wait` to deliver an exit status. In `Call::kExit` we take the bitwise AND of `UINT8_MAX` and the number the user passed us. That keeps the low eight bits, so ordinary exit codes range from 0 to 255. For a child that didn't call `Exit` of its own accord, we'll put together an eight-bit number too. We'll keep the low seven bits for the cause of the fault and put a 1 in the remaining top bit.

Try it with the 13 we just saw. If we count up from bit 0 at the low end, the top bit is bit 7. Shift an unsigned 1 left by seven bits (`1U << 7U`) and we get `0x80`, with a 1 in the top bit only. Subtract 1 and we get `0x7f`, with a 1 in each of the seven low bits. Use bitwise AND `&` to keep the low seven bits of the cause code, then bitwise OR `|` to combine what's left with `0x80`, and out comes 141:

```text
  00001101    13
& 01111111   127
  00001101    13
| 10000000   128
  10001101   141
```

Replace 13 with 15 and the two lowest bits are both 1. The result is `10001111`, which is the 143 we were looking for in decimal. We can check the arithmetic right in Bash, too. `$((...))` has Bash evaluate the expression in parentheses, so what goes to `printf` is the resulting number.

```bash
printf '%d\n' "$((128 | (13 & 127)))" "$((128 | (15 & 127)))"
```

::: warning
What do you think the shell would print if I wrote a user program that simply did `return 141;`? The same `exit 141`, because the kernel keeps all eight bits on a normal exit. And in the other direction, when we squeeze a fault cause into the low seven bits, we lose anything above those seven bits. So read the result alongside the preceding `fault: pid ...` line. Don't mistake our little experiment for Linux signal numbers or the status format you get from `waitpid`. <RefLink :id="2" preview="Linux waitpid has separate checks for normal exit and termination by a signal." />
:::

## Changing Just the Lines After Last Time's Printout

Open `kernel/core/dispatch.cpp` and find the `Kernel::run_slice` we changed last time. Keep everything from `StartSlice` through `Print("\n");`. Replace the temporary `Require(false, ...)` and the `return;` below it with the following code, leaving all the existing closing braces in place.

```cpp
            constexpr uintptr_t kFaultFlag = 1U << 7U;
            Require(current.pid != process::kInitPid, "initial process fault");
            tasks_.finish(current,
                          static_cast<long>(kFaultFlag | (kTrap.cause & (kFaultFlag - 1U))));
            return;
```

You might be wondering why there's another `Require` here. What we decided to terminate was an ordinary user process. If even `init`, process 1, faults, who's going to wait for the outermost shell and start it again if it exits abnormally? I haven't given `init` a parent of its own, so in that case we still print `panic: initial process fault` and shut down. Even when `init` calls `Exit` itself, we still have to check that the low eight bits of the number it gives us are zero.

Take another look at the `else` we left in place last time. The only cases we've singled out are the timer interrupt and the user `ecall` we already know about. Everything else ends up here. You won't find an `if (cause == 13 || cause == 15)` in the code. We handle it this way because we've enabled only the interrupts we need in this teaching environment. If we enable another interrupt later, we'll need to recognize it. We can't go blaming a user program for a notification from a new device.

This time we'll print the full `kTrap.cause` for people to read, but give the parent the short result we just calculated. Print the truncated cause and someday we won't be able to tell two causes that differ in the high bits apart. Now let's follow the call to `tasks_.finish` and see who gets the result.

## How an Exit Code Ends Up in Another Process's Register

Turn to `Processes::finish` in `kernel/process/process.cpp`. We don't need to change this function, but notice the `caller.space.reset();` at the start. Remember `csrw satp, zero` and `sfence.vma` in the assembly from last time? We switched away from the user page table on the way back from user mode, so now we can free the pages we were using just a moment ago. Once `reset` returns the code and stack pages to the pool, don't expect to find the original arguments on the user stack anymore.

Next we have to take care of any children of the faulting process itself. For an ordinary run of `fault`, this loop won't find any. But if the process has children, we need to mark any still in the table as having no parent. And there's no point keeping children already in `kZombie` around for a parent that will never come back. Look at that: we changed one call, and the exit handling we wrote at Station 8 is doing the work for us again.

Follow the code down to the part that hands the result to the parent. Here's the code we've already written so you can read through it with 141 in place of `code`:

```cpp
auto* parent = find(caller.parent);
if (parent && parent->state == State::kWaiting && parent->waiting_for == caller.pid) {
    parent->context.args.first = code;
    parent->waiting_for        = 0;
    parent->state              = State::kReady;
} else if (parent) {
    caller.status = code;
    caller.state  = State::kZombie;
    return;
}
caller.state = State::kFree;
```

Suppose the shell has already called `Wait(3)` when `fault`, process 3, runs into trouble. We can follow `caller.parent` to find that shell. Read the `if` all the way to the end. Once we've checked the parent's state, we still have to check who it's waiting for. If the parent is waiting for process 4, we can't hand it the exit code for process 3.

If it really is waiting for process 3, we put 141 in `parent->context.args.first`. Look closely. What we're changing here is the kernel's saved copy of the parent's `a0`. We'll never need to restore the faulting child's own registers again. Only after we set the parent to `kReady` and the scheduler picks it again will `RunUser` restore that 141 to the processor's `a0`. And that's how `Wait(3)` in the shell returns 141.

What if the parent's time slice runs out just as it returns from `Spawn`, and the child faults before the parent calls `Wait`? Look at the second branch. We leave 141 in the child's `status`, change its state to `kZombie`, and return. This is also where we end up if the parent is waiting for a different child. When it eventually calls `Wait(3)`, `Processes::wait` checks whether the `parent` of process 3 is the caller's ID. Only after confirming that relationship does it hand over 141 and then mark the child's slot `kFree`.

Don't be too quick to dismiss that `return` in the middle. If we let this branch reach the `kFree` below it too, somebody else could reuse the slot before the parent even got a look at the result we saved. If the parent itself is already gone, of course, nobody's coming to collect the result and we can give the slot back straight away.

## At Last, No More Booting Three Times

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target run
```

When `cppos>` appears, type `fault`, `fault kernel`, and `fault text` in that order, waiting for the prompt to come back each time before entering the next command. This time I ran `hello` afterward too, and waited for its greeting before typing `exit` to shut down.

```text
cppos> fault
fault: pid 3 cause 13 address 0
exit 141
cppos> fault kernel
fault: pid 4 cause 13 address 2149580800
exit 141
cppos> fault text
fault: pid 5 cause 15 address 65536
exit 143
cppos> hello
hello from user
cppos> exit
all processes reaped, free pages: 256
```

At last we can see the process IDs keep counting up. If you still end up back in the terminal on the first try, check whether that temporary `Require(false, ...)` is still in `run_slice`. If `panic: unreaped process` appears below the cause code, check whether we reached `finish` and whose state we wrote back, `parent`'s or `caller`'s. If the same line from `fault` keeps repeating, press `Ctrl+C` to stop this run of the emulator and check whether we sent the faulting process back to its original `pc`.

There's one more question I'd like you to ask here. We got a `cppos>` after each of the three runs of `fault`, but back at Station 12 we also had `init` restart the shell if it exited abnormally. If we got a different shell, could you tell from the prompt? [Next time we'll check the process ID twice](./05-prompt.md) and see if a file we wrote before the fault is still there too.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="C Extension for Compressed Instructions" url="https://docs.riscv.org/reference/isa/v20250508/unpriv/c-st-ext.html" />
<ReferenceItem :id="2" author="Linux man-pages" title="wait(2) — wait for process to change state" url="https://man7.org/linux/man-pages/man2/wait.2.html" />
</ReferenceCard>
