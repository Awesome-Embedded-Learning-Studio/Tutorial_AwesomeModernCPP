---
title: "What a Zombie Process Keeps After the Child Exits"
description: "We let hello exit before Wait, reproduce the lost exit code, and check separately when the address space is released and when the process table entry is reclaimed."
chapter: 8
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
  source: documents/vol8-domains/operating-system/cppos/ch08-wait/04-zombie.md
  source_hash: 898d5536c83c0a141f63b09ddcf570b47932e558459e0d5816b5e11a1fcdeefb
  translated_at: '2026-12-29T06:08:06+00:00'
  engine: anthropic
  token_count: 2905
---

# What a Zombie Process Keeps After the Child Exits

[We got 37 last time](./03-wait.md). Now that we've finally got `Wait` working, I'd like to try it once more. After `worker` exits, let's start an even simpler `hello`. It doesn't even call `Yield`. It just prints a message and returns `0`. Surely waiting for that to exit should be easier?

## Let's deliberately ask a little late

Go back to the terminal and open the parent program we just wrote, `user/diagnostics/parent.cpp`:

```bash
cd ~/cppos-lab/mine
```

Keep all the lines in `Main` that check `worker`. Scroll to the end of the function. The line that printed `37` is right next to the return statement:

```cpp
    Print("wait: status 37\n");
    return 0;
```

Insert the following code between those two lines:

```cpp
    const long kHello = Spawn("hello");
    if (kHello < 0 || Yield() != 0) {
        return 1;
    }
    const long kResult = Wait(kHello);
    if (kResult == -1) {
        Print("parent: Wait returned -1\n");
    }
    if (kResult != 0) {
        return 1;
    }
    Print("parent: got zero\n");
```

I saved the return value of `Wait` in `kResult` because we want to check the result of one call twice. If we wrote `Wait(kHello)` in each of the two `if` statements, we'd actually be trying to collect the exit code twice. We'll try that very thing in the next article.

Restart the kernel in the terminal. We're still using the `finish` from last time, which can only deliver an exit code on the spot.

```bash
cd ~/cppos-lab/mine
cmake --build build-08 --target run
```

```text
child: running
child: resumed
wait: status 37
hello from user
parent: Wait returned -1
panic: initial process failed
```

We just saw `hello` say hello. Why can't we find it when we ask for its exit code? Remove the `|| Yield() != 0` we just added, leaving only the creation failure check `if (kHello < 0)`. When I ran it again, the last three lines changed to this:

```text
hello from user
parent: got zero
all processes reaped, free pages: 256
```

We ran exactly the same `hello` both times. Look at the run with `Yield`. `parent` gave up the CPU, the kernel set it to `kReady`, and `hello` got picked next. When `hello` called `Print`, we were back in the kernel. But did `Write` change the state of `hello`? Look at the loop in `run_slice`. The state of `hello` is still `kRunning`, so it's the one that keeps running. Right up to the point where it executed `Exit(0)`, `parent` never got a chance to return from that `Yield`, let alone reach the `Wait` that follows.

Now turn back to the `Processes::finish` we wrote last time. We did find the parent, but its state was `kReady`, so we didn't enter the `if` that hands over the exit code. Keep going and there's just one line left:

```cpp
caller.state = State::kFree;
```

And just like that, the slot `hello` occupied in the table is free. When `parent` finally gets another turn and comes looking for the ID of `hello`, our `find` skips right over that slot.

Put `|| Yield() != 0` back. We'll keep working with the program that gave us the error. If we just deleted that part and left it at that, the parent would have to call `Wait` before the child exited to get the result it wanted. At the next station, once we let timer interrupts interrupt user programs, the parent may not even get to decide when it reaches `Wait`.

## Does a process that no longer runs still need a stack

Turn back to `boot/user.cpp` and look at how we hand off the return value in `UserStart`:

```cpp
Exit(Main(args));
```

By the time we execute `Exit`, `Main` has already returned the integer. Once the kernel has that number from a register, why would we ever go back into the address space of `hello` to fetch `0` from its stack again?

Let's sort out what we still need. In a moment `parent` will give the kernel a process ID. We need `pid` to find the original process and `parent` to confirm that it's the parent asking. Then we have to hand over an integer, so we'll keep an extra `long` in the process table for the exit code. As for the instructions, argument, and stack of `hello`, we'll never restore this process to execute another instruction. We can give its pages back now.

A process that has exited but whose parent hasn't collected its result yet is called a **zombie**. Look up `wait` in the Linux manual and you'll see that the kernel keeps information such as the ID, termination status, and resource usage of a terminated child. Our `Process` is a fixed-size object. Even after we change its state, the name and the saved registers still take up their little bit of space. We haven't gone out of our way to shrink the object, but the original user stack has already gone back to the pool. <RefLink :id="1" preview="The NOTES section of Linux wait(2) explains why a process still occupies a process table entry after it exits." />

Open `kernel/process/process.hpp` and add this just below the `kWaiting` we wrote in the `State` enum:

```cpp
    kZombie,
```

Scroll down to `struct Process` and add a member to store the exit code below `waiting_for`:

```cpp
    long status = 0;
```

We'll use the state to tell whether there's an exit code to collect. If you used `status != 0` for that, what would you do with our `hello`? Zero is precisely the result we're waiting for.

## When it's the child's turn to exit

Open `kernel/process/process.cpp` and replace all of the `Processes::finish` from last time with this version. Start reading at `auto* parent`. We'll walk through the extra loop at the top later, when we look at `parent` itself exiting.

```cpp
void Processes::finish(Process& caller, long code) {
    caller.space.reset();
    for (auto& child : slots_) {
        if (child.state != State::kFree && child.parent == caller.pid) {
            child.parent = process::kNoParent;
            if (child.state == State::kZombie) {
                child.state = State::kFree;
            }
        }
    }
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
}
```

Try `worker` first. The parent is already waiting, and it's waiting for this very child, so we write `37` into the parent's saved `a0`. Notice that after we take the branch that writes the return value, we still execute the assignment at the end of the function, setting the slot for `worker` to `kFree`. Even if the scheduler hasn't picked the newly ready parent yet, the exit code already has a home. There's no need to keep a slot for `worker` to be reaped later.

Now try `hello`. Its parent is still in the table, but the parent's state is `kReady`. We store `0` in the `status` of `hello` itself and change its state to `kZombie`. I put a `return` here on purpose. Leave it out and the very next statement will change the `kZombie` we just wrote back to `kFree`. We'll see that `Wait returned -1` from the start of the article all over again.

Notice the very first line, `caller.space.reset()`, too. Whichever branch we take later, we release the exiting process's address space as soon as we enter the function. `Space` hands `root_`, which holds the root page table, to `ReleaseTree` for cleanup. Both the user pages and the page table pages go back to the pool. The kernel keeps the process table itself, so writing to `caller.status` doesn't require us to access the user pages we just released.

::: warning
We can release the page tables here because we've already returned from `RunUser`. Open `kernel/device/rv64/trap.S` and follow `from_user` down to the two instructions that deal with page tables. We cleared `satp` and then executed `sfence.vma`. Don't move `reset()` to a point where we're still using those page tables. And certainly don't release the address space of the parent waiting to resume in `wait`.
:::

## When the parent exits before its children

Let's reverse the roles. This time it's `parent` going through `finish`. Suppose it started two children. One has already exited and the other has only just become ready. If all you do is look for the parent of `parent` itself, what happens to the child that's already exited? The only process that could collect its result is gone. Should we keep its slot occupied forever?

So before we look for the exiting process's parent, we need to find its children in the table. Look at the loop at the top again. We skip free slots and compare the parent ID recorded in each process with the ID of the process that's exiting:

```cpp
if (child.state != State::kFree && child.parent == caller.pid) {
```

For a child that's still alive, we set its parent ID to `0` and let it keep running as usual. When it exits in turn, `find(0)` naturally won't find a parent, so we'll reach the end of the function and free its slot. For a child that's already `kZombie`, we can free the slot right now. It's already called `Exit`.

> If you're familiar with Linux, you may be wondering who adopts these orphaned processes. We haven't implemented adoption here, and even the `parent` we run at boot can exit before its children. Setting the parent ID to zero is our little kernel's own way of handling this.

## The parent comes back for the result

We need to replace `Processes::wait` in `process.cpp` too. Think about what happens if we only change `finish`. Now `find` can indeed find `hello`, but as soon as the old `wait` finds it, it puts the parent into the waiting state. Can a child that's already exited come back and wake it up?

```cpp
void Processes::wait(Process& caller, long child) {
    auto* target = find(child);
    if (!target || target->parent != caller.pid) {
        caller.context.args.first = UINTPTR_MAX;
    } else if (target->state == State::kZombie) {
        caller.context.args.first = target->status;
        target->state             = State::kFree;
    } else {
        caller.waiting_for = child;
        caller.state       = State::kWaiting;
    }
}
```

Look at the two lines in the middle. This time the parent itself is running. We just write the result we already have into its saved register, then free the slot for `hello`. We haven't changed `caller.state` at any point. It's still `kRunning`, so there's no need to go back out and have the scheduler choose again. As for the child's `space.reset()`, we already did that at exit.

Now keep that `Yield` from the beginning, go back to the terminal, and run the kernel again:

```bash
cmake --build build-08 --target run
```

We can see `parent: got zero` again. But that final `256` only tells us all the pages were back before shutdown. How could we tell if we waited until `Wait` to give them back?

## Count free pages before Wait

I'd like you to make a separate copy for this experiment so we don't keep adding print statements to the kernel we're writing here. Copy only the source files and build configuration. We'll generate `build-08` afresh in the new directory. If `mkdir` says `wait` already exists, choose another name for the experiment and change the paths that use it below too.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/wait && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/wait/
cd ~/cppos-lab/lab/wait
pwd
```

Make sure the directory ends in `lab/wait`, then open `kernel/core/dispatch.cpp` in the copy. Find the `while` in `Kernel::run`. There's just one line in the loop body to begin with:

```cpp
        run_slice(*current);
```

Add the following prints right after that line, inside the loop's closing brace. Now every time `run_slice` returns, we can count the pages and check whether the process that just ran has become a zombie.

```cpp
        Print("pid ");
        Decimal(current->pid);
        Print(current->state == State::kZombie ? " zombie, free " : " other, free ");
        Decimal(Pages::self().available());
        Print("\n");
```

We're creating a new `build-08` in the copy.

```bash
cd ~/cppos-lab/lab/wait
cmake -S . -B build-08 -G Ninja
cmake --build build-08 --target run
```

Here are the lines I got in the emulator. Your image may come out a different size from mine. What we want to compare is the free page count after two exits during the same boot.

```text
pid 1 other, free 236
child: running
pid 2 other, free 236
child: resumed
pid 2 other, free 246
wait: status 37
pid 1 other, free 236
hello from user
pid 3 zombie, free 246
parent: got zero
pid 1 other, free 256
all processes reaped, free pages: 256
```

Start at `236` on the first line. At this point `parent` has created `worker` and stopped running because it called `Wait`, so the kernel has returned to the scheduling loop. When `worker` voluntarily gives up the CPU, we count `236` again because it still needs its stack. Only once the serial console prints `child: resumed` do we see the free page count go up by ten.

Take another look at `pid 2 other, free 246`. In our program `other` only tells us the state isn't `kZombie`. How do we know the slot is free? Look at the `wait: status 37` immediately afterwards. The parent received `37`, so we took the direct delivery branch. Go back to `finish` and you'll see this branch leads to the `kFree` at the end. Even though the slot is free, `current->pid` still holds `2`, so we can still print it.

When `parent` starts `hello` next, the free page count drops back to `236`. When `hello` exits, it's back up to `246`. But look at the `pid 3 zombie` in front. At the time of the print, the parent hasn't even returned from `Yield`. How could it have collected the exit code? We counted `246` both times because in both cases only the parent still held its pages. Counting pages alone can't tell us whether the next new process can take that process table slot.

## Plenty of pages but no room to start hello

Let's try one more experiment in `lab/wait`. Keep the page-counting code we just added and open the parent program in the copy, `user/diagnostics/parent.cpp`:

This time replace only `Main` with this function. The boot process takes one slot. We'll let copies of `hello` that have already exited occupy all seven remaining slots and only call `Wait` once the table is full.

```cpp
int Main([[maybe_unused]] const char* args) {
    long children[7]{};
    for (auto& child : children) {
        child = Spawn("hello");
        if (child < 0 || Yield() != 0) {
            return 1;
        }
    }
    if (Spawn("hello") != -1) {
        return 1;
    }
    Print("parent: no slot\n");
    if (Wait(children[0]) != 0) {
        return 1;
    }
    const long next = Spawn("hello");
    if (next <= children[6] || Wait(next) != 0) {
        return 1;
    }
    Print("parent: reused slot\n");
    return 0;
}
```

Make sure your terminal is still in `~/cppos-lab/lab/wait`, then run the kernel in the copy. Starting with the last zombie, here's what I got on the serial console:

```bash
cmake --build build-08 --target run
```

```text
pid 8 zombie, free 246
parent: no slot
pid 1 other, free 236
hello from user
pid 9 other, free 246
parent: reused slot
pid 1 other, free 256
all processes reaped, free pages: 256
```

There are still `246` free pages in the pool, but `spawn` has searched all eight slots without finding a single `kFree`. It doesn't even get to try loading the image. We collect just the result of `children[0]`, and that one free slot is enough to start `hello` again. The new process gets `9`. It doesn't get the old ID `2` along with the slot. When the parent itself exits, the loop we just added has to free the slots of the remaining six zombies too. Without it, you'll see `panic: unreaped process`.

Look below `parent: no slot`. Did you get `parent: reused slot` later? If that second line is missing, go back to `wait`. After taking `status`, did it set the slot for `hello` to `kFree`? If the free page count drops every time you print `zombie`, look back at `finish`. Did you put `space.reset()` after the branch that returns early? We've only changed the experiment copy. The `parent` in the original project still starts just two programs.

When you're done, type `cd ~/cppos-lab/mine` to return to the original project. Let's [wait again with the same ID](./05-reap.md) and see whether the first child to exit can wake up a parent that has two children at once.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="Linux man-pages" title="wait(2): NOTES" url="https://man7.org/linux/man-pages/man2/waitpid.2.html" />
</ReferenceCard>
