---
title: "The Parent Is Waiting: Who Hands Back 37"
description: "We take the waiting parent out of the rotation, write the exit code into its saved a0 when worker exits, and resume just after ecall."
chapter: 8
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
  source: documents/vol8-domains/operating-system/cppos/ch08-wait/03-wait.md
  source_hash: 110cdf4ce8460f03cbebd6169e60448af7f35c5b50900892fefd6df843311cb2
  translated_at: '2026-12-29T06:08:06+00:00'
  engine: anthropic
  token_count: 2734
---

# The Parent Is Waiting: Who Hands Back 37

Last time we [replaced hello with worker](./02-parent.md), and these two lines appeared on the serial console:

```text
parent: resumed
child: resumed
```

I'm tempted to call `Yield` one more time in `parent`. There's only one `Yield` in `worker`, so surely two in `parent` would do? We could try that with the program in front of us. But suppose I add a loop to `worker` and have it call our `Yield` after each iteration. Now you'd have to read all the child's source before you dared write the parent. And if the number of iterations depends on user input, who could we ask about that while we're writing the program?

Let's just have `parent` tell us exactly which process to wait for. We won't worry about how many times the child gives up the CPU along the way when we write `parent`. Once the child actually exits, the kernel will let `parent` get its exit code back from this call to `Wait`.

## Give worker a different return value

Go back to the terminal and open the `worker` we wrote last time:

```bash
cd ~/cppos-lab/mine
```

We checked whether the process ID had changed and returned `1` if the check failed. Keep that branch. Replace just the final `return 0;` with these two lines:

```cpp
    constexpr int kChildStatus = 37;
    return kChildStatus;
```

I picked `37` because a successful `Yield` returns zero, `GetPid` gives `worker` the ID `2` this time, and the failed check returns `1`. If we deliberately choose a number different from all of those, our check won't pass by sheer luck if we mistake the child's ID for its exit code.

Replace `parent.cpp` in the same directory with the following. We can drop both `Print` calls from last time. We'll print just one message, and only if `Wait` really returns `37`.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    constexpr long kChildStatus = 37;
    const long     kChild       = Spawn("worker", "child");
    if (kChild < 0 || Wait(kChild) != kChildStatus) {
        return 1;
    }
    Print("wait: status 37\n");
    return 0;
}
```

What we pass to `Wait` is the ID that `Spawn` returned. What we want back is the number the child passed to `Exit`. If `Spawn` has already failed, there's no child to wait for. The `kChild < 0` on the left of `||` is already true, so we don't make the call on the right.

Open `kernel/abi/syscall.hpp` and pick up where we assigned number 4 to `kSpawn` last time:

```cpp
    kWait = 5,
```

Open `user/runtime/runtime.hpp`, the header shared by user programs. Add this below the declaration of `Spawn`:

```cpp
long Wait(long pid);
```

Next, open `user/runtime/runtime.cpp` and add this after the definition of `Spawn`:

```cpp
long Wait(long pid) {
    return rv64::Invoke(Call::kWait, pid);
}
```

You can compile the two user programs separately in the terminal. We're still using C++23, and neither of the following targets needs to link the kernel yet.

```bash
cd ~/cppos-lab/mine
cmake --build build-08 --target kernel_app_parent kernel_app_worker
llvm-objdump -d build-08/kernel-programs/parent.elf | grep -A1 ecall
```

There's that `ret` after `ecall` again. Think about it for a moment. When we enter the kernel, `a0` holds `2`. By the time `ret` is about to execute, we want to read `37` from that very same `a0`. But `worker` hasn't even executed its first instruction yet. How could the kernel know its exit code now?

## Who gets the CPU while we wait

You might be tempted to write a `while` in the kernel that keeps checking whether `worker` has exited. But we gave QEMU `-smp 1` in `cmake/qemu.cmake`. We only have one CPU! Look at `Kernel::run` again. If we stay in `system_call` checking the table, when will we ever get back out to `tasks_.next()`? `worker` won't even get to run, let alone exit.

We need the C++ function handling this system call to return to the scheduling loop, even though `Wait` in the user program can't return yet. That sounds a bit odd at first. Pull up `Kernel::run_slice` alongside this:

```cpp
void Kernel::run_slice(Process& current) {
    while (current.state == State::kRunning) {
        const auto kTrap = RunUser(&current.context, current.space.satp());
        Require(kTrap.cause == rv64::kUserEcall, "unexpected user trap");
        system_call(current);
    }
}
```

Notice that when `system_call` returns, we check `current.state` again. As long as the parent is no longer `kRunning`, we won't execute `RunUser` right away. The parent's registers are still saved in `current.context`. But out in the outer loop, `Processes::next()` picks a process in `kReady`. If we set the state to `kReady` as we did for `Yield`, we're back where we started.

Open `kernel/process/process.hpp` and find the `State` enum we wrote. Add a state specifically for waiting just below `kRunning`:

```cpp
    kWaiting,
```

The scheduler will naturally skip it when it looks for a ready process. Here's a concrete example of what people mean when they say a process blocks. If we've created several children for the parent, we also need to know which one it's waiting for. Add one more line after `parent` in `Process`:

```cpp
    long waiting_for = 0;
```

Next, find the declaration of `finish` in `Processes` and replace it and the old comment above it with these two declarations. When the child exits, we need to pass that `37` to the process table too.

```cpp
    void wait(Process& caller, long child);
    void finish(Process& caller, long code);
```

Open `kernel/process/process.cpp` and replace the old `Processes::finish` with the next two functions. This time we'll only try the case where the parent is already waiting. In the next article we'll cover the child exiting early.

```cpp
void Processes::wait(Process& caller, long child) {
    auto* target = find(child);
    if (!target || target->parent != caller.pid) {
        caller.context.args.first = UINTPTR_MAX;
        return;
    }
    caller.waiting_for = child;
    caller.state       = State::kWaiting;
}
```

We look up the ID we received in the table. If there's no matching process at all, or if we find one but it isn't the caller's child, `Wait` must report an error immediately. Try `Wait(GetPid())`. The table certainly contains the ID `1` of `parent` itself, but its parent ID is `0`, different from its own `1`. If we only checked that `find` found something, `parent` would have to wait for itself to exit before it could keep running. And the code that makes it exit can't run until it resumes.

Now look at the success branch. We haven't even touched `args.first`. We don't have an exit code to give the parent yet, so all we've done is save the ID it's waiting for in `waiting_for`. By the time the child calls `Exit`, `caller` in the function below will be `worker`.

```cpp
void Processes::finish(Process& caller, long code) {
    caller.space.reset();
    auto* parent = find(caller.parent);
    if (parent && parent->state == State::kWaiting && parent->waiting_for == caller.pid) {
        parent->context.args.first = code;
        parent->waiting_for        = 0;
        parent->state              = State::kReady;
    }
    caller.state = State::kFree;
}
```

Put your finger on the line where we decide what to do with `code`. Who needs to read `37` out of `a0` when `Wait` returns? We've just trapped into the kernel from `worker`, whose saved `a0` already holds the exit code. Here's an example of getting this wrong. Don't put it in the project:

```cpp
caller.context.args.first = code;
```

All we've done is write `37` back into the child's saved register. When we reach the end of the function, we'll free that slot. What about the parent? When it resumes, it'll still read the `2` it passed in originally. So the field we need to change is `parent->context.args.first`.

Once we find the parent, we make a point of comparing `waiting_for` too. Suppose the parent is waiting for child `3` and child `2` exits early. Just because they have the same parent, we can't hand the exit code of `2` to the `Wait` that's waiting for `3`. We haven't written the code to store an exit code nobody wants just yet, so we'll come back to this in the next article.

## Which instruction we resume at

Go back to `kernel/core/dispatch.cpp`. I've included the whole revised `Kernel::system_call` this time. You can just edit `kExit` and add the `kWait` case after `kSpawn`. In particular, don't lose the `pc +=` line we already had before the `switch`.

```cpp
void Kernel::system_call(Process& caller) {
    auto&               args      = caller.context.args;
    constexpr uintptr_t kExitMask = UINT8_MAX;
    caller.context.pc += rv64::kEcallBytes;
    switch (args.call) {
    case Call::kExit:
        Require(caller.pid != process::kInitPid || (args.first & kExitMask) == 0,
                "initial process failed");
        tasks_.finish(caller, static_cast<long>(args.first & kExitMask));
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
    case Call::kSpawn:
        args.first = spawn(caller);
        return;
    case Call::kWait:
        tasks_.wait(caller, static_cast<long>(args.first));
        return;
    case Call::kInvalid:
        break;
    }
    args.first = UINTPTR_MAX;
}
```

Take the addresses in the disassembly we saw [when we first wrote Spawn](./01-spawn.md). On my build, `ecall` was at `0x10094` and the following `ret` at `0x10098`. When a user-mode `ecall` traps into S-mode, `sepc` records the address of the instruction that raised the exception. We save it on trap entry, then add the length of `ecall`, `4`, here. That's why the parent resumes at `ret` the next time we restore it. Your build may give you different addresses. It's the distance between the two instructions we care about. <RefLink :id="1" preview="ECALL saves its own address, not the address of the following instruction." />

If you advance normally for all other system calls but forget to add four to `pc` when handling `kWait`, the parent will execute `ecall` again when it wakes up. The `37` we just put in `a0` will now be the ID of the next process to wait for. Don't add four again in `finish` either. We already did that when the parent entered the kernel.

Why do we also do a bitwise AND in `kExit`? We've agreed to treat just the low eight bits as the exit code. `UINT8_MAX` is `255`, so using it as a mask keeps only those eight bits, leaving us a number from `0` to `255`. Now look at `Require`. Only `parent`, the program we started at boot, has to finish with zero now. With the check from the last station, the kernel would report an error as soon as it saw `worker` return `37`. When would the parent ever get to check it?

## Why worker gets another turn after yielding the CPU

Run the following command in the terminal. If you built the user programs separately earlier, we still need to put them back into the kernel image. Building `run` directly takes care of that too.

```bash
cd ~/cppos-lab/mine
cmake --build build-08 --target run
```

```text
child: running
child: resumed
wait: status 37
all processes reaped, free pages: 256
```

Look at that. `worker` definitely called `Yield` once, so why is it the one that runs next? We left `parent` in `kWaiting`. The scheduler made a full pass and the only ready process it found was `worker`. Only when `worker` exited did we change `parent` to `kReady`. Is `parent` running at that point? It still has to wait for the scheduler's `next()` to pick it.

## A look at a0 before the parent wakes up

After all this talk of saved registers, where can we actually see the value change from `2` to `37`? I'd like you to add a few temporary lines in `Kernel::run`. Just after `run_slice` returns and before the scheduler chooses the next process, we have a chance to see what things look like when the child has exited but the parent hasn't resumed yet.

Open `kernel/core/dispatch.cpp` and put the following immediately after `run_slice(*current);`, still inside the braces of the `while`. We'll watch just process `1` so we don't print the `a0` of `worker` itself too.

```cpp
        for (const auto& slot : tasks_.entries()) {
            if (slot.pid == process::kInitPid && slot.state != State::kFree) {
                Print(slot.state == State::kWaiting ? "waiting" : "ready");
                Print(", target ");
                Decimal(slot.waiting_for);
                Print(", saved a0 ");
                Decimal(slot.context.args.first);
                Print("\n");
            }
        }
```

Save the file and run the regular kernel again. Here's what I saw:

```bash
cmake --build build-08 --target run
```

```text
waiting, target 2, saved a0 2
child: running
waiting, target 2, saved a0 2
child: resumed
ready, target 0, saved a0 37
wait: status 37
all processes reaped, free pages: 256
```

The first time `run_slice` returns, we've just handled the `Wait` from `parent`. Even though `target` and `saved a0` show the same number, they're two different members of `Process`. Look back at `wait`. We explicitly wrote to `waiting_for`, but the `2` in `a0` is the argument passed in from user mode. We haven't touched it yet.

Why do we get the exact same lines again after `child: running`? This time `run_slice` ran `worker`, which just called `Yield`. We changed the state and saved return value of `worker`. Next door, `parent` is still waiting, of course. If you see `saved a0` change to zero here, check whose `Context` you used to write the return value for `Yield`.

The most interesting line is the one with `ready`. We can already read `37` in the kernel, but the parent hasn't printed `wait: status 37` yet. Even if other ready processes are ahead of it, the parent doesn't need to call `Wait` again. When its turn comes, we just restore its saved registers.

Once you're done, remove the entire `for` loop we just added and keep the original `run_slice(*current);`. I distinguished only waiting and ready in the printout because we're watching the boot process specifically between this return from `run_slice` and the call to `next`. If you want to use the code elsewhere later, you'll need to recognize running processes too.

## Try a number bigger than 37

I removed those prints and added `256` to the `37` in `worker.cpp`, changing the return value to `293`. When I tried `run` again, the parent still printed `wait: status 37`. Change it to `38`, though, and the serial output ends like this:

```text
child: running
child: resumed
panic: initial process failed
```

We haven't written any code in the kernel that compares a value with `37`. It was `parent` that got an unexpected return value and returned `1` itself, triggering the check on the boot process. Restore the constant in `worker` to `37`, repeat `run`, and wait until you see `wait: status 37` on the serial console again before moving on.

::: warning
If you see `panic: unreaped process`, the scheduler can't find a ready process, yet some slot in the process table is still occupied. Start with the condition in `finish`. In particular, compare `parent->waiting_for` with the exiting process's `pid`, not its `parent`. If you don't even see `child: running`, look back at what `wait` does after setting the parent to `kWaiting`. We need to return to the scheduling loop right away.
:::

Now I'd like to give `parent` something else to do and let it call `Wait` when it's done. If the child has already exited by the time we come back to wait for it, can the `find` we just wrote still find it? Let's [have hello exit before Wait](./04-zombie.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
</ReferenceCard>
