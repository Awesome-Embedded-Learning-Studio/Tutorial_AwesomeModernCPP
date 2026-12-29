---
title: "How Many Times Can We Collect the Same Exit Code"
description: "We check what happens when we wait twice or wait for the wrong process, reap two children in reverse order of exit, and run six tests on the Station 8 kernel."
chapter: 8
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch08-wait/05-reap.md
  source_hash: 8d56086a957ed6640cb3a18740a00e845a372c7cd70f16b777ad29472dcc687f
  translated_at: '2026-12-29T06:08:28+00:00'
  engine: anthropic
  token_count: 3168
---

# How Many Times Can We Collect the Same Exit Code

When we [counted free pages last time](./04-zombie.md), `hello` had already exited, but `parent` could still use its ID to ask for its exit code. What if `parent` asks one more time by mistake? Turn to the end of `finish` and see just how many places we found to store an exit code.

When `worker` exited, we wrote `37` into the parent's saved `a0`. The next time the parent calls `Wait`, it has to put the process ID to look up into `a0`. It no longer needs that `37`. But look at the entry for `hello`. We left the exit code in `status`. Even after the parent collected it once, we never wrote a single `status = 0` to clear it.

Could we use a zero to mean the result has already been collected? Think about what `hello` just returned. That number was already zero before the parent came to collect it. To tell whether we've handed the result over, we need to see whether we can still look up the original process ID.

## Have the parent check the second result too

If you've just finished the page-counting experiment, type these lines in the terminal to get back to `mine` and open `user/diagnostics/parent.cpp`. We're back to editing the C++23 project in `mine`. Let's not take those temporary prints from the experiment directory along to the next station.

```bash
cd ~/cppos-lab/mine
pwd
```

Replace it with the following. I've changed the message where we used to print `parent: got zero`. Count the `Wait` calls in the two `if` statements. Each time we get the exit code we wanted, we wait one more time with the very same ID.

```cpp
#include "user/runtime/runtime.hpp"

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
    return 0;
}
```

Walk through the first `if`. If creation succeeds, the condition on the left is false, so we evaluate `Wait(kChild)`. We expect `37` this time. Any other number takes us into the `if` to return `1`. Only if we really got `37` do we evaluate that last `Wait(kChild)`. If we don't get the `-1` we want right away this time, you won't see the output from `Print` below either.

Now look down at `hello`. We deliberately kept the `Yield` before the first `Wait` to let `hello` exit before the parent came to wait for it. We want `0` the first time, and again the second wait must give us `-1`. When you see the word *reap* in a manual, this is what it means: the parent collects the exit result and the kernel reclaims the process record it kept. When we print `reaped once` on the serial console, we mean we got the result of that process just once.

```bash
cmake --build build-08 --target run
```

```text
child: running
child: resumed
wait: status 37
hello from user
wait: reaped once
all processes reaped, free pages: 256
```

If you're scanning the serial output for `-1`, remember that we haven't formatted the number for printing yet. Even the `37` above is part of a fixed string. We can infer the return values from the output because we wrote those conditions and put the messages after the checks passed.

Find the second wait for `hello`. Leave the first `Wait` alone and change just the rightmost `-1` to `0`. This time we'll insist on getting zero twice:

```cpp
if (kHello < 0 || Yield() != 0 || Wait(kHello) != 0 || Wait(kHello) != 0) {
    return 1;
}
```

Try `run` again and look at the end of the serial output:

```text
hello from user
panic: initial process failed
```

We didn't even get to print `wait: reaped once`. Once you've tried it, change the rightmost comparison back to `Wait(kHello) != -1`.

## Where the kernel writes minus one

When we waited for `hello` a second time, where did the kernel fill in the return value of `Wait`? Turn to `Processes::wait`. There's just this line in the branch for a missing target:

```cpp
caller.context.args.first = UINTPTR_MAX;
```

That's the largest value an unsigned integer type can represent. How did the `long` result turn into `-1` by the time we got back to the user program?

Go to `kernel/device/rv64` and find the `ret` immediately after `ecall` in `cpu.S`. In this RV64 project we use `uintptr_t` to save register contents. Writing `UINTPTR_MAX` puts in 64 one bits. When we restore the registers, the assembly puts all 64 ones back into `a0`.

Now open `cpu.hpp` in the same directory. What's the declared return type of `EnvironmentCall` doing there as `long`? With the `lp64` we're using, that signed integer also occupies 64 bits, and this bit pattern represents `-1`. So the `UINTPTR_MAX` you see in the kernel tests and the `-1` the user program gets are the very same return value.

Last time we limited normal exit codes to the range `0` to `255`. Even if the child actually executes `Exit(-1)`, the kernel takes only the low eight bits and hands `255` to the parent. Try changing the constant `worker` returns to `-1`, setting the `kChildStatus` that `parent` expects to `255`, and changing the printed `37` to `255` too. Then try `run` again. Remember to put both constants and the printed text back to `37` afterwards.

> Our `Wait` only waits for a specific child to exit, and on success we get the exit code directly. Look up POSIX `waitpid` and you'll see that once it has waited for a child, it returns the child's ID. We have to get the status from another argument and check whether the child exited normally. Don't take our interface here straight over to a Linux program. <RefLink :id="1" preview="Compare the return value, status argument, and ECHILD in waitpid." />

## The parent is waiting for b but a exits first

You may have noticed that our `parent` always collects the result of one child before creating the next. If the parent has two children, how do we know the one exiting now is the one it's waiting for? Look at the last comparison in `finish` before we wake the parent:

```cpp
parent->waiting_for == caller.pid
```

If I removed that condition now and woke a waiting parent whenever I saw one, the program above really wouldn't catch it. We've only ever left it one child to wait for. How could we possibly wake it for the wrong one?

Let's try the process table on its own under Linux. The `test/process.cpp` from the last station already has code to read an image from an ELF file. Compare it with the new test. The `diff` below just shows the differences and exits with `1` if the contents differ. If you've added exercises of your own, use the differences to merge the changes into your tests. Don't overwrite your work with the `cp` that follows.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch08-wait"
diff -u test/process.cpp "$ref/test/process.cpp"
```

If you're using the original tests from the last station with no extra changes, you can run this command in the terminal. We're replacing just this long test, leaving the process table and kernel code we wrote by hand untouched.

```bash
cp ~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch08-wait/test/process.cpp test/process.cpp
```

Find `wait_order` in there. We use the same image twice, creating `a` and then `b`, but the parent wants to wait for `b`. The `Image` here comes from `hello.elf`. The test won't execute its RISC-V instructions on Linux. We'll call `next()` and `finish()` ourselves to arrange which process exits first.

```cpp
    tasks.wait(*parent, kSecond);
    auto* first = tasks.next();
    Check(first->pid == kFirst);
    tasks.finish(*first, 11);
    Check(parent->state == State::kWaiting && first->state == State::kZombie);
    auto* second = tasks.next();
    Check(second->pid == kSecond);
    tasks.finish(*second, 22);
    Check(tasks.next() == parent && parent->context.args.first == 22);
    tasks.wait(*parent, kFirst);
    Check(parent->context.args.first == 11);
```

The easiest part to get wrong, I think, is what happens once `11` is available. The parent is already waiting, and it really is one of its children that's exited, but we have to let it keep waiting. It wants `b`, so the `11` from `a` has to stay in the slot for `a`. Only when `b` exits too do we write `22` into the parent's `a0`. Look at the final `wait`. We've already received `22` when we go back and collect the `11` that's been there all along.

A few lines further down, we create another process called `new`. Look at where `spawn` starts searching for free slots. The old slot for `a` is free, and this time `new` gets it. But the ID `new` gets is even higher than that of `b`. Ask again with the old `kFirst` and the kernel must immediately write `UINTPTR_MAX` into the parent's saved `a0`. The parent must still be running too. We can't let it accidentally start waiting for `new`.

## Have a process wait for someone else's child

We just tried having the parent wait for `b` while `a` exited early. I'd like to try a different error too. The process exists, but it's not the caller's child at all. Go back to `wait_order` and find the point where we just picked `a`. We're about to have it exit with `11`:

```cpp
    Check(first->pid == kFirst);
    tasks.finish(*first, 11);
```

Insert these four lines between the two above. While `a` is still running, we'll have it wait for `b`:

```cpp
    tasks.wait(*first, kSecond);
    Check(first->state == State::kRunning);
    Check(first->context.args.first == UINTPTR_MAX);
    Check(parent->state == State::kWaiting && parent->waiting_for == kSecond);
```

This time it's `a` calling `wait`. Both `a` and `b` have parent `1`. We can indeed find `b` with `find(kSecond)`, but the `parent` of `b` differs from the `pid` of `a` itself. We must reject the request on the spot. We can't put `a` into the waiting state, much less change the parent that was already waiting for `b`.

```bash
cd ~/cppos-lab/mine
cmake --build build-08 --target host_process
ctest --test-dir build-08 -R '^host\.process$' --output-on-failure
```

Here we build `host_process`, then ask CTest to run only the test named `host.process`. If you edit the test but type just the last line, you may still be running the old program. Once that test passes, let's try a comparison. <RefLink :id="2" preview="The --test-dir, -R, and --output-on-failure options in CTest." />

## How to tell which wait error to fix

Pay attention to the line number in the error. Even if both failures are in `wait_order`, we still need to ask whether `a` had exited when the error occurred. Use the line where we had `a` exit with `11` as a marker:

```cpp
    tasks.finish(*first, 11);
```

Keep the four lines we just added to the test. We'll make a separate copy in the experiment directory so that if we close the terminal halfway through, we won't have to remember exactly what we changed when we come back. If you've already created `wait-errors`, choose another name for the copy below.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/wait-errors && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/wait-errors/
cd ~/cppos-lab/lab/wait-errors
pwd
cmake -S . -B build-08 -G Ninja -DBUILD_TESTING=ON
```

Check that the directory ends in `lab/wait-errors` and open `kernel/process/process.cpp` in the copy. Find the condition right after `find` in `Processes::wait`. For now we'll check only whether the target process exists. Replace the line starting with `if` with this one:

```cpp
if (!target) {
```

Now the caller can wait for any ID we can find in the process table. Rebuild the test in the copy and run it again:

```bash
cmake --build build-08 --target host_process
ctest --test-dir build-08 -R '^host\.process$' --output-on-failure
```

My error message this time included the following text. Your line number will depend on how many lines you added to the test. It's the `Check` the error points to that we're looking for.

```text
check failed in void (anonymous namespace)::wait_order(Image)
```

Go to that line number in the copy of the test. We land on the second line we just added:

```cpp
Check(first->state == State::kRunning);
```

At this point `a` has just asked to wait for `b`. We haven't even reached the line that makes `a` exit. How could `finish` have got it wrong? Trace `first` back up through the test. The last function to receive it was the `wait` we just changed. Without the parent check, the kernel saw that `b` was still alive and let `a` start waiting too. But when `b` exits, it only knows to look for its parent. It won't wake up its sibling `a`.

Go back from the test to `kernel/process/process.cpp` in the copy and restore the parent check in `wait`:

```cpp
if (!target || target->parent != caller.pid) {
```

Repeat the build and test commands above. Once `host.process` passes, scroll down to where `finish` is about to wake the parent. This time we'll check only that the parent still exists and is waiting, deliberately ignoring who it's waiting for. Replace the original condition with this line, then rebuild and rerun the test:

```cpp
if (parent && parent->state == State::kWaiting) {
```

The failure is still in `wait_order` this time, but now the line I found is the one after we make `a` exit:

```cpp
Check(parent->state == State::kWaiting && first->state == State::kZombie);
```

See how `a` didn't fall into the waiting branch by mistake? It exited normally with `11`. This time `finish` saw that the parent was `kWaiting`, wrote `11` into the parent's `a0`, and freed the slot for `a`. The parent wanted the result of `b`, yet we haven't even kept the result of `a` for it.

Restore the process ID comparison in `finish` too, then run the test again:

```cpp
if (parent && parent->state == State::kWaiting && parent->waiting_for == caller.pid) {
```

On Arch with CMake 4.5.2, I saw `100% tests passed out of 1`. Once you've confirmed that `host.process` passes, go back to the original project and compare the two implementations:

```bash
cd ~/cppos-lab/mine
diff -u kernel/process/process.cpp ../lab/wait-errors/kernel/process/process.cpp
```

If the contents of the two files are identical, your terminal won't print another character. We've restored the process table implementation in the copy. The four lines that have `a` wait for `b` are still in `test/process.cpp` in the original project.

Go back to `test/process.cpp` and look at `lifecycle`. It creates and reaps a child 100 times. The loop variable starts at zero. Look at `wait` on even iterations. The parent is already waiting before the child even gets to run. On odd iterations it waits until the child has exited to collect the result. Each time we collect a result, the free page count must go back to the value we recorded when only the parent was present. We can't compare it directly with `256` here. The parent is still using its own pages.

After the loop finishes, we have the parent exit with a child still in the ready state. The check `orphan->parent == 0` is for the parent ID we deliberately changed for surviving children last time. We haven't forgotten the child that was already a zombie either. The checks for `slot.state == State::kFree` on every slot at the end of the function cover it too.

## Bring the serial tests up to date too

Open `test/boot.cmake` and replace the block at the top from `set(expected` through its matching closing parenthesis. Keep the code below that starts QEMU and searches for each piece of output.

```cmake
set(expected
    "child: running"
    "child: resumed"
    "wait: status 37"
    "hello from user"
    "wait: reaped once"
    "all processes reaped, free pages: 256")
```

Run the full set of tests in the terminal, then take another look at the printed messages in the serial log. The text you saw when you first ran `run` on its own went straight to the terminal. The log below is generated separately when we run `check`.

```bash
cd ~/cppos-lab/mine
cmake --build build-08 --target check
tail -n 6 build-08/kernel.elf.serial.log
```

On my machine `host.pages`, `host.space`, `host.elf`, and `host.process` all passed. QEMU then ran both the regular kernel and the kernel with undefined behavior checks. I tried two sets of tools in the same Arch Linux environment. This run used CMake 3.28.3, and here's the summary:

```text
100% tests passed, 0 tests failed out of 6
```

If you're using CMake 4.5.2 on Arch, you'll see `100% tests passed out of 6`, without the `0 tests failed` in the middle.

::: warning
If you only see the two `rv64` tests, check whether you've specified a cross-compilation toolchain for the entire project on Linux. We only set the processor separately for the RV64 targets. The Linux tests still need the native compiler. If `host.process` has passed, look for these words in the serial test error:

```text
Missing or out-of-order event
```

Follow the log path in the error message to see the actual output. In particular, make sure you've replaced the `A: running` from the old test.
:::

So far we've had `parent` voluntarily stop to wait, and `worker` call `Yield` of its own accord. But suppose `parent` is already waiting and the child at the front of the queue just keeps computing. Will the child behind it ever get to run? At the next station I'd like you to [have the CPU switch processes when time is up](../ch09-preempt/index.md) and try to get another program's output to appear in the middle of a long loop.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="The Open Group" title="POSIX: wait, waitpid" url="https://pubs.opengroup.org/onlinepubs/9699919799/functions/waitpid.html" />
<ReferenceItem :id="2" author="Kitware" title="CTest command-line reference" url="https://cmake.org/cmake/help/latest/manual/ctest.1.html" />
</ReferenceCard>
