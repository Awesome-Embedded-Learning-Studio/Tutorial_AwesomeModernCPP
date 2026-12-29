---
title: "After Both Processes Exit: Checking for All 256 Free Pages"
description: "We follow a user program from return to page table reclamation, check the serial output order for both kernels, then deliberately leave pages unreturned and report the wrong process ID."
chapter: 7
order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch07-processes/06-reap.md
  source_hash: 3a2396f75d03b73988cff9ab46916ba27cc4c44f9e02e1b6e29c537d496bc650
  translated_at: '2026-12-29T06:25:28+00:00'
  engine: anthropic
  token_count: 3781
---

# After Both Processes Exit: Checking for All 256 Free Pages

[Last time](./05-worker.md) we followed `worker` all the way to `return 0`. The enclosing `Exit` took that zero and passed it to the kernel. Now we're tempted to take a shortcut. We've already made `Space` manage its own page table. Could we just set the state to `kFree` when a process finishes and let `Space` give the pages back when it's destroyed?

Before you answer, look back at `kernel/process/process.hpp`. Where exactly do those eight `Space` objects live? At Station 6 we had a local variable in `run_image`, so it was destroyed when the function returned. Now we've put it in the process table, and the enclosing `Kernel` manages the whole table. Assign a value to `state` and the `space` next to it is still very much alive.

## Letting A Exit Without Waiting for B to Return Pages Too

Suppose B still has a long calculation ahead when A exits. If you wait until we're done with `Kernel` to return A's pages, the pool might be just a few pages short when we want to load another program in the meantime. We'd like a batch of pages to become available as soon as A exits. Let's keep working on our C++23 project on Linux:

```bash
cd ~/cppos-lab/mine
```

Add `finish` after the closing brace of `Processes::next`. The function body has just two statements. We'll even take the first one out on purpose in a moment to see what happens.

```cpp
void Processes::finish(Process& caller) {
    caller.space.reset();
    caller.state = State::kFree;
}
```

If `reset` is a little hazy, follow `Space::reset()` one level deeper. The `root_` that manages the root page table is a `std::unique_ptr` with a deleter we wrote ourselves. Now we ask it to set the pointer to null. If the original pointer was non-null, it goes to our deleter. We can release ownership of this tree right here without waiting for the entire `Space` object to be destroyed. <RefLink :id="1" preview="unique_ptr::reset passes the old non-null pointer to the stored deleter." />

We still need to distinguish what we're going to give back. Open `kernel/memory/space.cpp` and find the deleter implementation, our `Space::ReleaseTree::operator()`. When we find a lower-level page table, we recurse down into it. Only when we find a user leaf entry do we return the user page it points to. Once we've walked the current page table, we return it too. Don't forget that each process's page table also contains kernel mappings, all pointing to the same kernel code and data. When A exits, we can't give back the kernel B still needs along with it!

::: warning Is the processor still using this page table
We can call `reset` here because we're already back from `RunUser`. Look at `from_user` in `trap.S` and you'll find `csrw satp, zero` followed by `sfence.vma`. We're on a single-core machine. By the time we get back to C++ to handle exit, the processor no longer translates addresses through that tree. If you give the pages that make up a table to someone else to modify while you're still using it, you can no longer count on the address translations that follow. <RefLink :id="2" preview="RISC-V has separate requirements for switching and synchronizing address translation." />
:::

Now look at the second statement. All we do is change the state to free. We don't zero the old `pid`, `name`, or any of `context`. So if we see a record with a `pid` of 1 later, can we say process 1 is still alive? We have to look at the corresponding state in the process table. The next successfully loaded process will replace the entire record. Until then `next()` only recognizes ready records, so of course it won't run with the old registers.

## When It's Safe to Shut Down

Open `kernel/core/dispatch.cpp` and find `Kernel::run` from the fourth article. The `while` runs once for each process it selects. We have to wait until it can't select another before checking. Here's the entire function. All you need to add is the remaining lines after the loop's closing brace.

```cpp
void Kernel::run(const char* initial) {
    const auto kImage = find_image(initial);
    Require(tasks_.spawn(kImage, initial, "A") == process::kInitPid, "first worker");
    Require(tasks_.spawn(kImage, initial, "B") > process::kInitPid, "second worker");
    while (auto* current = tasks_.next()) {
        run_slice(*current);
    }
    for (const auto& slot : tasks_.entries()) {
        Require(slot.state == State::kFree, "unreaped process");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked frames");
    Print("all processes reaped, free pages: ");
    Decimal(Pages::self().available());
    Print("\n");
}
```

Remember deliberately leaving two entries `kRunning` on Linux and getting `none`? Leaving the `while` only tells us there are no ready entries. We still have to ask whether each record is free. Even if all eight records are free, if we really did skip that line we were tempted to leave out earlier, we'd still have to check the page pool to find out. Notice the `Decimal` at the end. It prints the available page count we just read. We didn't write the number 256 into the string.

Next open `boot/kernel.cpp`. The loader and the kernel have now taken over what `run_image` used to do. Replace the old function and the headers we no longer need with the small block below. We still enter through `KernelMain`. Only once `run` has finished the checks above and returned do we ask the firmware to shut down.

```cpp
#include "kernel/core/dispatch.hpp"
#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Kernel{}.run("worker");
    Shutdown();
}
```

Now we can watch the serial port. It's fine if you've opened a new terminal. The commands below specify the cross-compilation header directory again from scratch. For now we'll only run the ordinary kernel. We'll connect the tests for Station 7 later.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-07 -G Ninja
cmake --build build-07 --target run
```

We got this line in the OpenSBI boot messages:

```text
Platform HART Count         : 1
```

Scroll all the way down to see our own lines:

```text
A: running
B: running
A: resumed
B: resumed
all processes reaped, free pages: 256
```

If you see `panic: first worker`, we haven't even passed the check on the first creation yet, let alone reached a call to `Yield`. Open the assembly file generated this time, `build-07/kernel-programs/images.S`:

Search for `name_worker` and compare it with the name passed by `KernelMain`. Make sure you didn't include the `.elf` extension too. Once you leave the editor we can also check the final kernel. We found the following three labels. Your addresses may differ:

```bash
llvm-nm -n build-07/kernel.elf | grep _worker
```

```text
0000000080202c6e r name_worker
0000000080202c75 r data_worker
0000000080203fe5 r end_worker
```

If you see `A: resumed` before `B: running`, we did at least load the same `worker` twice. We went back to the `kYield` branch and tried taking out the following statement. That gave us exactly this order:

```cpp
caller.state = State::kReady;
```

Although A entered the kernel, `run_slice` looked at its state and found it still running, so back we went to A. Only after A exited did B get a turn to say hello for the first time.

Step through the diagram below to step three, “A calls Yield.” In the diagram A has already gone from running back to ready, but in the faulty version above A is still running. If you see the same order, check that `kYield` is modifying the caller's own record.

<CpposTaskWalk scene="yield" />

## Having the Tests Check the Order for Us

Our last boot test is still looking for `hello from user`. Run `check` right now and even if all five lines in front of us are correct, the script won't find the old greeting we agreed on. We'll use the process test and test configuration from the reference directory here. The two `cp` commands below replace existing files with the same names. If you've added anything to the old tests yourself, don't copy directly. Compare with `diff -u` and merge the changes.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch07-processes"
cp "$ref/test/process.cpp" test/
cp "$ref/test/CMakeLists.txt" "$ref/test/boot.cmake" test/
cmake -S . -B build-07 -G Ninja -DBUILD_TESTING=ON
cmake --build build-07 --target check
tail -n 5 build-07/kernel.elf.serial.log
tail -n 5 build-07/kernel_ubsan.elf.serial.log
```

On Linux you should still see our original `host.pages`, `host.space`, and `host.elf` first. Here's the second half of what we got with CTest 4.5.2:

```text
    Start 4: host.process
4/6 Test #4: host.process .....................   Passed    0.01 sec
    Start 5: rv64.kernel
5/6 Test #5: rv64.kernel ......................   Passed    0.10 sec
    Start 6: rv64.kernel_ubsan
6/6 Test #6: rv64.kernel_ubsan ................   Passed    0.09 sec

100% tests passed out of 6
```

With CMake 3.28.3 we're looking for the same six tests, but the summary line at the end will look like this:

```text
100% tests passed, 0 tests failed out of 6
```

Open `test/CMakeLists.txt` and you might wonder why `host_process` depends on `kernel_app_hello` when we're running `worker`. Look at `main` in `test/process.cpp`. It reads the ELF file named by `argv[1]`. On Linux we're still doing the loading experiment from earlier. Borrowing an existing `hello.elf` is enough. Of the four host tests, only `host.process` needs the path to `hello.elf`. You can build and run the other three separately without waiting for us to compile a user program.

Scroll up to `rollback`. It borrows every page in the pool before it tries to create a process. After each failure we return one page and try again with a free slot in the same process table. That way we can even try running out of pages partway through loading. On every failure we check that the free page count hasn't dropped and make sure `next()` can't select a half-loaded process. When we finally succeed, we still have to get ID 1.

The last two tests actually run `worker`. You'll find `expected` in `test/boot.cmake`. Each time the test finds a piece of expected text, it searches only the output after it for the next one. If A says `resumed` too soon, once we've found `B: running` we won't find the `A: resumed` that's supposed to follow. We're checking output order. Debugging output you insert in between won't necessarily fail the test. If the program runs forever, the script also sets a 20-second limit for QEMU. You can press `Ctrl+C` to stop a manual `run` too. <RefLink :id="3" preview="CMake's execute_process can limit child process runtime and report a timeout in the result variable." />

## Seeing Exactly When the Pages Come Back

We have a working project now, so let's do the experiments where we deliberately break things somewhere else. Type the lines below in Bash. `mktemp` creates a fresh directory for us every time. We'll put only the sources and configuration there, leaving out the old build directories. Note the path printed by `echo`. If you switch terminals, you'll need it to get back into the copy.

The `build-07` in the copy is new too.

```bash
cd ~/cppos-lab/mine
mkdir -p ~/cppos-lab/lab
trial=$(mktemp -d "$HOME/cppos-lab/lab/process-XXXXXX")
echo "$trial"
cp -R CMakeLists.txt base boot cmake kernel scripts test user "$trial/"
cd "$trial"
cmake -S . -B build-07 -G Ninja
```

Find the `kExit` branch. We want to count the free pages both before and after calling `finish`, so replace just the call with the following lines. Keep the `Require` before it and the `return` after it. We're printing numbers directly from the kernel here, without going back through the user program's `Write`.

```cpp
Decimal(Pages::self().available());
tasks_.finish(caller);
Print(" -> ");
Decimal(Pages::self().available());
Print("\n");
```

Save and run the ordinary kernel in the copy. Here's what we got:

```bash
cmake --build build-07 --target run
```

```text
A: running
B: running
A: resumed
236 -> 246
B: resumed
246 -> 256
all processes reaped, free pages: 256
```

Look, A has finished its second line and B's `resumed` hasn't appeared yet, but the page pool has already gained ten pages. That's the timing we wanted to check. Exactly how many pages come back depends on the ELF file you loaded and how many pages we mapped for it. Don't put the number ten in `finish`. Just follow each process's page table tree to reclaim its pages.

Now let's restore `dispatch.cpp` in the copy. Use `pwd` to make sure you're still in the copy under `lab`, then get the file back from the project we just got working.

```bash
pwd
cp ~/cppos-lab/mine/kernel/core/dispatch.cpp kernel/core/
```

Next open the process table implementation in the copy, `kernel/process/process.cpp`:

Find `finish` and temporarily comment out `caller.space.reset()`, leaving only the statement that changes the state. Save, exit, and run again:

```bash
cmake --build build-07 --target run
```

```text
A: running
B: running
A: resumed
B: resumed
panic: leaked frames
```

If we moved the check to after `Kernel{}.run` returned and let the temporary `Kernel` object and the process table be destroyed together, we might actually miss this problem. It's because we check inside `run` now that we can see the processes have clearly ended but the pages they used still haven't made it back to the pool.

## Does the Process ID Come Back with the Free Slot

Let's revisit the `full.cpp` we used for [process creation](./02-spawn.md). Last time we packed eight processes into the table and the ninth attempt failed. If you skipped that experiment, go back and write that little program now. We'd like to take the first process out and load a new one to see if it uses the slot we just freed. We're going back to `mine` to compile the host experiment here, so the missing `reset` in the copy won't get in our way.

If you're still in the experimental copy, type `trial=$PWD` to save its absolute path. We'll use `cd "$trial"` to return in a moment. If you opened a new terminal, assign the actual path that `echo` printed earlier to `trial`. Let's go back to `mine` and check the little program we're about to copy:

```bash
cd ~/cppos-lab/mine
```

Check that the loop still starts at 0 and tries nine times. Is the line that creates the process inside it the following one? If you tried an empty name last time, remember to put `"hello"` back. An empty name won't pass the check in `named`. We wouldn't even be able to pick the first process we want to exit.

```cpp
const long pid = tasks.spawn(image, "hello", "A");
```

Save and close the file, then recompile and run with the commands in the second article. Make sure the first eight attempts get IDs 1 through 8 and only the ninth fails. We still have `reuse.cpp` from Station 2 for checking that an entire page is zeroed, so we'll pick a different name this time rather than overwrite it:

```bash
cp ~/cppos-lab/lab/full.cpp ~/cppos-lab/lab/process-reuse.cpp
```

Append the following code after the original loop of nine creation attempts, still inside the final closing brace of `main`. We'll save the ID from before exit separately in `old`. When you look at the original slot in a moment, you'll see why keeping just a `Process*` won't do.

```cpp
    auto* p = tasks.next();
    if (!p) return 3;
    const long old = p->pid;
    tasks.finish(*p);
    std::printf("finished=%ld free=%zu state-free=%d satp=%#lx\n", old,
                Pages::self().available(), p->state == State::kFree, p->space.satp());
    const long fresh = tasks.spawn(image, "again", "Z");
    std::printf("new=%ld slot0=%ld free=%zu\n", fresh, tasks.entries()[0].pid,
                Pages::self().available());
    while (auto* current = tasks.next()) {
        std::printf("%ld ", current->pid);
        tasks.finish(*current);
    }
    std::printf("free=%zu\n", Pages::self().available());
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/process-reuse.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  kernel/process/{process,load,elf}.cpp -o ~/cppos-lab/lab/process-reuse
~/cppos-lab/lab/process-reuse build-07/kernel-programs/hello.elf
```

We'll skip the first few lines we saw last time. From the line where creation failed onward, here's what we got:

```text
pid=-1 free=176
finished=1 free=186 state-free=1 satp=0
new=9 slot0=9 free=176
2 3 4 5 6 7 8 9 free=256
```

Just after ID 1 exits, we print the value from `satp()` too. It's back to 0 and we have a free slot. Load again now and we get ID 9. Although the ninth call failed last time, we didn't use up the ID. The newcomer fits right into index 0, and the original pointer still points at this spot in the array. Read `p->pid` again and you get the new process's ID. If you want to keep the ID of the process that exited, save what you need separately before someone else takes its slot.

On the last line we deliberately printed each ID we picked too. You might think ID 9 should come first since it's at index 0. But we already called `next()` once to get ID 1 earlier, so this time we have to start at index 1. That puts the new ID 9 after ID 8. Only now have we finished all the processes. Look at the final `free=256`. Even after using the same slot twice we've returned every last page.

We'll need that kernel copy again. Type `cd "$trial"` in the terminal and check with `pwd`. Look for the experiment directory starting with `lab/process-` at the end of the path. If the variable is gone, use the path you noted earlier to go straight to the copy. Don't break the working project in `mine`.

## Adding a Test for the Kernel That Always Answers 1

We're still in the same copy. Get the original `process.cpp` back from `mine` to restore the line that returns the pages, then open the file that dispatches system calls:

```bash
cp ~/cppos-lab/mine/kernel/process/process.cpp kernel/process/
```

Search for `case Call::kGetPid:` and change only the assignment immediately after it to the following. Don't touch `spawn`, which issues process IDs:

```cpp
args.first = 1;
```

Save and close the file. Let's have the original tests check this kernel that always answers 1:

```bash
cmake --build build-07 --target check
```

We've already seen that all six tests can still pass with this change. This time open the user program `user/diagnostics/worker.cpp` in the copy:

Immediately after the line that prints `running`, add a check specific to this startup order:

```cpp
if (args[0] == 'B' && kPid != 2) {
    return 1;
}
```

Run the ordinary kernel again. This time you won't see A come back to say hello. Ours stopped at these lines:

```bash
cmake --build build-07 --target run
```

```text
A: running
B: running
panic: worker failed
```

B spotted the problem right after printing `running`. When the kernel handled its exit status, the condition in `Require` was false, so we shut down immediately. Leave the new check in `worker` for now. Go back to `kernel/core/dispatch.cpp` in the copy and restore the assignment in the `kGetPid` branch:

```cpp
args.first = caller.pid;
```

Try `run` again. Can A finish what it was saying now? All we restored this time was the kernel's answer, and B really did get 2. If you want to reverse the creation order too, you'll have to remove the check we wrote specifically for B.

We'll continue to Station 8 with the original `mine`. If you're still in the copy, restore the two files there to their pre-experiment versions too, then go back to `mine` and run the tests once more. If you accidentally edited `mine`, don't turn around and overwrite it with the experimental copy. Restore the changes one at a time using [the system calls](./03-yield.md), [the original worker](./05-worker.md), and `finish` at the start of this article.

```bash
pwd
cp ~/cppos-lab/mine/kernel/core/dispatch.cpp kernel/core/
cp ~/cppos-lab/mine/user/diagnostics/worker.cpp user/diagnostics/
cd ~/cppos-lab/mine
cmake --build build-07 --target check
tail -n 5 build-07/kernel.elf.serial.log
```

Look at the working project's serial output again. Compare the four lines A and B print in turn with the ones above. At the very end we still need this line from the kernel itself:

```text
all processes reaped, free pages: 256
```

Don't close the window just because all six tests passed. We've just seen that always answering 1 can pass them all too. Check `dispatch.cpp` once more to confirm that `kGetPid` returns `caller.pid` and `kYield` changes the state back to `kReady`. As for the `finish` we wrote in `process.cpp`, keep both statements, the one that returns the pages and the one that marks the slot free.

This time we had the kernel shut down as soon as it saw the wrong exit status. That's convenient for spotting mistakes. But when you run a program on Linux, even if it returns 1, we can't have all of Linux exit along with it! Suppose we write a program that starts another program and wants to collect the number it returns once it's done. Can `finish` still give the slot to someone else right away? At the next station let's try [waiting for a program to finish](../ch08-wait/index.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="std::unique_ptr::reset" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/reset.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: sepc, satp and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="3" author="CMake" title="execute_process" url="https://cmake.org/cmake/help/latest/command/execute_process.html" />
</ReferenceCard>
