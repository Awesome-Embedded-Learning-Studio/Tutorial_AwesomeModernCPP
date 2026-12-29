---
title: "Recording Who Started Whom in the Process Table"
description: "We add a parent ID to Process, follow process creation to see when an ID gets assigned, and have parent try to start missing and then hello."
chapter: 8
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
  source: documents/vol8-domains/operating-system/cppos/ch08-wait/02-parent.md
  source_hash: 15990640208136481348919dce2467b6e56f3c2c7da116fbd84630cbcf2e9a7f
  translated_at: '2026-12-29T06:06:48+00:00'
  engine: anthropic
  token_count: 2725
---

# Recording Who Started Whom in the Process Table

There's something curious about [the Spawn we just wrote](./01-spawn.md). The user program supplied only two arguments, but by the time we got to `tasks_.spawn`, I'd added `caller.pid` as well as the image we looked up. Since `parent` can get its own ID with a call to `GetPid()`, why not have it pass that ID along too?

Put yourself in another process's shoes for a moment. Suppose `parent` is actually process `1`, but program `2` also fills in `1` when it creates a child. When that child exits, who should get the result? The kernel already knows which process was running when it handles `ecall`. Why ask the user program to fill in the ID again, only to have to check it ourselves?

## Who started the first process

Let's trace this back to boot. When `KernelMain` calls `Kernel::run`, there's no user process running in the process table yet. I'd like to stick to our convention and reserve the first ID, `1`, for the program we run at boot. That leaves the unused `0` to mean no parent.

Go back to the project directory in the terminal and open the header where we set the size of the process table last time.

```bash
cd ~/cppos-lab/mine
```

Find `kInitPid` in `namespace process` and add a line immediately above it:

```cpp
inline constexpr long kNoParent = 0;
```

Save and exit, then open `kernel/process/process.hpp`, the header that defines a process:

Find `struct Process` and add the parent's ID next to the existing `pid`. I've included the original line here too. You only need to add the second one:

```cpp
long pid = 0;
long parent = 0;
```

`pid` holds the process's own ID. Now we'll use `parent` for the ID of the process that created it. Once we create `hello`, for instance, we should be able to read both `pid == 2` and `parent == 1` in its entry. When it's time to collect the exit code, we'll be able to check that it's the child's immediate parent asking to wait, much as `waitpid` does when waiting for a particular child by ID. <RefLink :id="1" preview="Compare the restriction to direct children in waitpid." />

By an entry we mean one `Process` object in the `slots_` array. If you're about to make `parent` a `Process*`, take another look at `finish` from the last station. When the process exited, we set `state` to `kFree` and left. The object's address didn't change one bit. The next time we look for a free slot, we might well put a new process at that very same address.

Suppose process `1` has exited and process `3` later takes its old slot. If all we kept was a pointer, following it now to read `pid` would give us `3`. But it was `1` that started `hello`. So we'll save the ID at the time and ask the process table when we need it: is process `1` still there?

> You'll see other kernels use pointers to represent family relationships. In that case, look at how they make sure the object still belongs to the original process. We have only eight slots, so we can check them one by one. For now, we don't plan to reassign an ID once we've used it either.

## Where to look up an ID

Stay in `process.hpp` and edit the `Processes` class. Replace the old declaration of `spawn` under `public:` with this line. Leave `next` and `finish` alone for now.

```cpp
    [[nodiscard]] long spawn(long parent, Image image, const char* name, const char* args);
```

Add one more declaration under `private:`, before `slots_`. I've put the lookup in the process table itself because we'll need it for both waiting and exiting.

```cpp
    [[nodiscard]] Process* find(long pid);
```

Open `kernel/process/process.cpp` and add this just below the line that includes `load.hpp`:

```cpp
#include "kernel/process/process_config.h"
```

Write `find` before the definition of `Processes::spawn`, outside the anonymous namespace at the top of the file.

```cpp
Process* Processes::find(long pid) {
    for (auto& slot : slots_) {
        if (slot.state != State::kFree && slot.pid == pid) {
            return &slot;
        }
    }
    return nullptr;
}
```

If you only write `slot.pid == pid`, running `hello` later might not expose the problem. Let's work through the `worker` that just exited at the last station. Its `slot.pid` was `2` before it exited. What about afterwards? `space.reset()` reclaimed the pages and `slot.state = State::kFree` freed the slot, but you won't find a single line assigning a new value to `slot.pid`. Read it now and it's still `2`.

Of course we can't hand out that stale record when someone looks up `2` again. But we also need to find a newly created `hello` that hasn't had its turn to run yet. That's why we exclude free slots here. If we only picked `kRunning`, we'd miss `hello` while it's waiting to run. We'll see something stranger still later on: a process that no longer runs, but that we still have to be able to find.

## Does a failed load use up a process ID

Go back to `ProcessBuilder` at the top of the file and replace the constructor that used to take just a `pid`. Check that `parent` follows `pid` in `Process`. We'll initialize the members in declaration order too.

```cpp
    ProcessBuilder(long pid, long parent) : pending_{.pid = pid, .parent = parent} {}
```

Why put the parent's ID in `pending_`? Look at the original code that names the new process and loads its image. We've been working on `pending_` all along. Only when all that work is done does `publish` move the prepared object into the table, taking the parent ID along with it. If we assign to the table's `slot.parent` directly before `publish`, `slot = std::move(pending_)` will overwrite what we just put there with the value in `pending_`.

Next, replace the entire definition of `Processes::spawn` in the same file with this one:

```cpp
long Processes::spawn(long parent, Image image, const char* name, const char* args) {
    const auto* owner = find(parent);
    if ((parent != process::kNoParent && (!owner || owner->state != State::kRunning)) ||
        next_pid_ == std::numeric_limits<long>::max()) {
        return -1;
    }
    for (auto& slot : slots_) {
        if (slot.state == State::kFree) {
            const bool kPublished =
                ProcessBuilder{next_pid_, parent}.named(name).load(image, args).publish(slot);
            return kPublished ? next_pid_++ : -1;
        }
    }
    return -1;
}
```

The opening `if` is a little long. It's easier to read if we plug in the numbers we have. At boot we pass `0`, and of course `find(0)` won't find a process. But we've specifically allowed the kernel to create the first process, so `parent != process::kNoParent` is false, and we don't even need to evaluate the checks on `owner` that follow.

When `parent` calls `Spawn` itself, though, the `1` we pass in must be in the table and must identify the process that's running. Try swapping `!owner` with the later access to `owner->state`, just on paper. If we pass the wrong ID and `find` returns a null pointer, we'd already be trying to read the process state through it before we got around to checking for null.

Now look at the `max()` check at the end. We still need to increment the ID on success, so once we reach the maximum value of `long`, we refuse to create a process. Why worry about running out of IDs with only eight slots in the table? Because we can reuse the slots left by processes that exit over and over again. We can hand out far more than eight IDs.

Now for `Spawn("missing")`. We've found a free slot, and `"missing"` fits within the name limit. It's only when we get to `LoadUser` that we discover the image is empty, and `load` takes the builder to `kRejected`. Follow that into `publish`. It requires the previous step to have reached `kLoaded`, so this time it returns `false`.

Work out the `return` expression with the value of `kPublished`. This time we take the `-1` to the right of the colon. The `next_pid_++` on the left never runs. So when we create `hello`, we still get `2`. Only after we take it does the next available ID advance to `3`.

## Create only parent at boot

Go back to `kernel/core/dispatch.cpp`. We'll replace all of `Kernel::run` and hook the `Kernel::spawn` we added last time up to the system call. I've kept both checks below the main loop. If something hasn't been reclaimed when the programs finish, we need to tell whether a process table slot is still occupied or some pages haven't made it back to the pool.

```cpp
void Kernel::run(const char* initial) {
    Require(tasks_.spawn(process::kNoParent, find_image(initial), initial, "") == process::kInitPid,
            "initial process");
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

Scroll up to `Kernel::system_call`. Find the `kInvalid` case and insert the code for `Spawn` just before it. The `args.first` here is the in-memory copy of the very `a0` that `parent` used to pass the program name's address.

```cpp
    case Call::kSpawn:
        args.first = spawn(caller);
        return;
```

Worried about overwriting that address? Recall what `spawn(caller)` on the right does. It reads both strings and loads the image for the new process before handing back the new process ID. By then the user program is expecting a return value in `a0`, so we no longer need the original address in that register.

Finally, open `boot/kernel.cpp` and find the line in `KernelMain` that starts `worker`. Change just the program we start and keep the `Shutdown()` that follows:

```cpp
Kernel{}.run("parent");
```

Start the modified kernel in the terminal:

```bash
cd ~/cppos-lab/mine
cmake --build build-08 --target run
```

```text
parent: spawned
hello from user
parent: resumed
all processes reaped, free pages: 256
```

Let's check that `2` we worked out. Go back to `parent.cpp` and find the check for a positive ID after we create `hello`. Temporarily replace the entire `if` with these lines and run the same `run` target again:

```cpp
if (kHello != 2) {
    return 1;
}
```

If you still see the same output, the failed attempt to start `missing` didn't use up `2`. You can also change `2` in the condition to `3` and try again. This time it's clearly `parent` that returns `1`, yet the kernel still reports `worker failed`. We still have the exit check from the last station! We'll change it in the next article. Once you're done, put the original check back:

```cpp
if (kHello <= 0) {
    return 1;
}
```

::: warning
For now, build only `run`. The `test/process.cpp` from the last station still takes three arguments to create a process, and `test/boot.cmake` is still looking for `A: running`. We'll update the tests together once we've changed the exit interface too. If `run` itself gives you an `initial process` error, check the name you pass at boot, then look for `parent` in the generated image table:

```bash
grep name_parent build-08/kernel-programs/images.S
```

:::

## Try an argument on the stack

We know `Spawn` passes two user-supplied addresses to the kernel. But in `Kernel::spawn`, both arrays holding the name and argument are local variables too. By the time `hello` can actually start running, `Kernel::spawn` has long since returned. Have you wondered whether the child's string might still be sitting in one of those local arrays?

I'd like to try an experiment with `worker`, because it prints the string it receives. Open the parent program's source file, `user/diagnostics/parent.cpp`:

Temporarily replace just `Main` with this function and keep the includes. No need to edit `worker.cpp`. We'll still have it return zero as it did at the last station.

```cpp
int Main([[maybe_unused]] const char* args) {
    char label[] = "old";
    const long child = Spawn("worker", label);
    if (child <= 0) {
        return 1;
    }
    label[0] = 'n';
    label[1] = 'e';
    label[2] = 'w';
    Print(label);
    Print(": parent\n");
    return Yield() == 0 ? 0 : 1;
}
```

When we're done changing `label`, the child hasn't had a turn to run yet. When it gets a chance to print its argument, what do you think we'll see, `old` or `new`?

```bash
cmake --build build-08 --target run
```

```text
new: parent
old: running
old: resumed
all processes reaped, free pages: 256
```

We finished loading the image and setting up the stack before `Spawn` returned. Follow `LoadUser` in `ProcessBuilder::load` to the loader implementation in `kernel/process/load.cpp`:

Scroll to the end of `map_stack` and see where we wrote the string:

```cpp
context.sp         = memory::kUserTop - process::kArgumentSize;
context.args.first = context.sp;
return space.write(context.sp, args, length + 1);
```

The `args` we passed in was in a local array in the kernel, but the destination of the write was the child's own stack. Adding one at the end brought the string's terminating zero along too.

Look up one more line. Who else got the stack address we just calculated? Last time we talked about `a0`, I said it held the address the user program supplied. Remember, that was the parent's `a0`. Now we're preparing the child's `a0`, and we're putting in the stack address where we just wrote the string. Naturally, when `UserStart` calls `Main(args)`, it still sees `old`. Even if you change every character of the parent's original `label`, the child's stack won't change along with it.

If you only see `new: parent` before an error, work backwards from `space` on the last line. Did we pass the newly created address space to `map_stack`? If we wrote to the parent's address space, where would the child read the string? Check too that `context.args.first` holds an address on the new stack. If you see a trail of unfamiliar characters after the letters, make sure the copy length is `length + 1`. Once you're done, restore the parent's `Main` to [the version that tries to start missing first](./01-spawn.md). We'll use it to look at execution order one more time.

## Why parent prints first

Follow the `while` in `run_slice`. When `Spawn` returns, `hello` is ready, but `parent` is still running. We haven't changed the state of `parent`, so the next `RunUser` restores it again. Only when `Yield` makes it ready does the kernel go back to the outer loop and choose the next process. That's why we see `parent: spawned` before `hello from user`.

Can we use `Yield` to wait, then? Find the line in `parent.cpp` that starts `hello` and replace it with the following, keeping the original variable name for now. Leave the `return 0` at the end of `worker` from the last station, and try `run` again:

```cpp
const long kHello = Spawn("worker", "child");
```

```text
parent: spawned
child: running
parent: resumed
child: resumed
all processes reaped, free pages: 256
```

There we are. `parent` has finished printing, and `worker` hasn't even returned from its own `Yield` yet. Undo that last change. We need another state for `parent` so that as long as the `worker` it's waiting for hasn't exited, it can't run even if its turn comes around. Let's write [Wait to wait for a specific child](./03-wait.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="The Open Group" title="POSIX: wait, waitpid (see the restriction to direct children)" url="https://pubs.opengroup.org/onlinepubs/9699919799/functions/waitpid.html" />
</ReferenceCard>
