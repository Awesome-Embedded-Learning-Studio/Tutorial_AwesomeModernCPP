---
title: "Why We Don't Start shell Directly at Boot"
description: "We'll have init start shell and wait for it, deliberately make process 2 return 1, and compare the serial logs for a restart, a normal exit, and a failure to start at all."
chapter: 12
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
  source: documents/vol8-domains/operating-system/cppos/ch12-shell/03-init.md
  source_hash: 475763a13eea01b3db6051aa7675bcd88200b415a3fed70aa2ba18aef28d83c7
  translated_at: '2026-12-29T06:15:58+00:00'
  engine: anthropic
  token_count: 2592
---

# Why We Don't Start shell Directly at Boot

We can already [edit a line of text](./02-line.md), and we've got `Kernel::run` ready to run a user program. If I wanted you to be able to type commands as soon as we boot, the easiest thing would probably be to change `Kernel{}.run("parent")` to `Kernel{}.run("shell")`.

But remember how `parent` used to check exit codes? If even one check failed, `Main` in `parent` returned 1 and the very next thing we saw was `panic: initial process failed`. We're just getting started on our shell. If I use `return 1;` in `Main` to report an error too, does the whole system have to stop along with it?

I'd like to keep a parent process around to start `shell` and decide what to do once the child hands back its exit code. If you asked to exit yourself, the parent can exit normally too. If `shell` reports an error and quits, we'll give it another chance. On some systems you'll see an `init` with process ID 1 after boot. We'll borrow that name too.

## Trimming Down the parent from the Previous Station

Go back to `mine` in the terminal. We already configured `build-12` when we wrote the line editor in the last article. This time we'll create a `user/system` directory alongside `user/commands`.

```bash
cd ~/cppos-lab/mine
mkdir -p user/system
```

Our `init` is an ordinary C++23 user program, just like `hello`. Put the following in the new file. I haven't even included any headers from the `kernel` directory here. Our existing user functions are enough.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    for (;;) {
        const long kPid = Spawn("shell");
        if (kPid < 0) {
            Print("init: cannot start shell\n");
            return 1;
        }
        const long kStatus = Wait(kPid);
        if (kStatus <= 0) {
            return kStatus < 0 ? 1 : 0;
        }
        Print("init: restarting shell\n");
    }
}
```

Cover up the `for (;;)` for a moment. How do the first few lines here differ from `run_child` at Station 11? We used to write `kPid > 0 && Wait(kPid) == expected`. If it matched, we went on to try the next program. If it didn't, we told `parent` the check had failed. Now we also have to decide whether to restart. How can we tell from a `bool` alone which step went wrong?

Suppose `Spawn` has given us a positive ID and `Wait` really has received exit code 1. We know the child has finished and we've even collected its result. That's why there's no `return` after `Print`. We'll go back to the top of the loop and call `Spawn` again to let a newly created process start the program over from the beginning.

But if `Spawn` gives us a negative number right off the bat, we don't even have a child to wait for. If I misspelled the name, you could make it look from the beginning a hundred more times and it still wouldn't find that misspelling in the in-memory directory. So we report `cannot start shell` on the spot and have `init` itself pass 1 back to its caller. We'll try this particular branch in a moment.

There's another negative number we can get, this one from `Wait`. As we saw at Station 8, we take the low eight bits of the child's exit code, so the values that can reach the parent run from 0 to 255. If you get `-1`, the wait operation itself failed. I have `init` return 1 here. If we haven't even figured out what happened to the previous child, how do we know whether there's another `shell` still reading from the serial port?

Finally, substitute zero into `kStatus <= 0` and look at the conditional operator inside. Zero is certainly not less than zero, so `Main` returns zero. This is where `init` will return when we type `exit` later on. If I'd written `kStatus < 0` instead of `kStatus <= 0`, even after a perfectly normal exit the next line would tell you `init: restarting shell`.

## Writing a shell That Will Only Fail Once

We haven't written the command loop yet, which actually makes this a good time to try `init`. I'd like `shell` to print the process table as soon as it starts and then deliberately return a nonzero exit code. But if we do that every time, the new `shell` will fail too and `init` will go on printing restart messages forever. Is there a number that changes each time the program starts?

Think back to `Processes::spawn`. We can reuse empty slots in the process table, but we increment `next_pid_` every time we successfully create a process. The first process at boot now is `init`, which takes ID 1, so the `shell` we create right afterward gets ID 2. If it returns an error code, the next process we create should get 3. Why not have just the one with ID 2 return 1?

Create `user/system/shell.cpp` and put in only the following few lines for now. When we [write the prompt in the next article](./04-prompt.md), we'll replace it with a program willing to read from the keyboard.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Ps();
    return GetPid() == 2 ? 1 : 0;
}
```

Notice the capital `P` at the start of `Ps()`. We're calling the user function in `user/runtime/runtime.cpp`, which makes a system call to ask the kernel to print the current process table. If I wrote `Spawn("ps")`, we'd create another process and change the IDs that follow. Besides, what we want to see is the process table while `shell` itself is running.

## How We Find It at Boot Once It's Built In

Open `cmake/rv64.cmake` and find the `foreach` in `cppos_image` where we listed the user programs last time. Replace the list at the top with the following, keeping the `get_filename_component` immediately after it and the image generation code below.

```cmake
    foreach(source IN ITEMS
            user/diagnostics/busy.cpp
            user/commands/cat.cpp
            user/commands/hello.cpp
            user/system/init.cpp
            user/commands/ls.cpp
            user/diagnostics/mark.cpp
            user/commands/mem.cpp
            user/commands/ps.cpp
            user/system/shell.cpp
            user/diagnostics/test.cpp
            user/commands/write.cpp)
```

Where did `parent.cpp` and `worker.cpp` go? You don't have to delete the files you wrote. Taking their names off the list is enough. The build script will no longer build them into the program directory for this kernel. If you're following along with the reference project, the old parent and child programs are already gone there. We do still need to keep `busy` and `mark` from Station 9, though. Later we'll type `test` ourselves to run them again.

Now open `boot/kernel.cpp`. We'll change just one name in this file. Here's what it looks like afterward, headers and all.

```cpp
#include "kernel/core/dispatch.hpp"
#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Kernel{}.run("init");
    Shutdown();
}
```

Why did we write `init` twice? Follow `Kernel::run` in. At the beginning, `mount_programs()` mounts the images listed by the build script in the in-memory directory. At this point `init` and `hello` are both just programs in the directory. Only the `files_.find(initial)` that follows looks up the name passed in by `KernelMain`. We require that we can start the program we find and that the ID we get back is `process::kInitPid`.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target kernel
grep '^name_' build-12/kernel-programs/images.S
cmake --build build-12 --target run
```

The `grep` above should show you `name_init` and `name_shell`. The old `name_parent` should be gone. You might still see `parent.elf` in `kernel-programs`, though. We've been using the same build directory all along, and files left over from last time don't necessarily get cleaned up along with the change. To confirm what's mounted this time, check which files the generated `images.S` still references.

Here's the end of the serial output after I put in the test version of `shell`. It exits on its own before you even have to type anything.

```text
pid state name
1 waiting init
2 running shell
init: restarting shell
pid state name
1 waiting init
3 running shell
all processes reaped, free pages: 256
```

## Where Process 2 Went

The first line, `1 waiting init`, tells us `init` is already waiting for its child. When `shell` calls `Ps`, it's the one running, so next comes `2 running shell`. Look in `boot/user.cpp`. The `Exit(Main(args))` in `UserStart` hands that 1 to the kernel. Don't confuse exit code 1 with process ID 1. The process exiting right now is precisely the one with ID 2.

Follow `finish` down in the kernel. The ID matches the one the parent was waiting for, so the kernel writes 1 back to the parent's saved `a0` and makes the parent ready again. By this point the child's address space has been released and its old table entry freed up. Only once the parent gets the processor again can `Wait` return with the 1 the child handed back. That's why we see `init: restarting shell` between the two process tables.

Now look at the second table. `init` still has its original ID of 1, but `shell` is already up to 3. We didn't wind back the `pc` of process 2 or leave its old stack around to pick up from next time. The kernel fetched the program of the same name from the directory again, prepared a fresh address space and registers for it, and started it at the entry point of `UserStart`. I deliberately printed the process table twice so you could distinguish restarting a program from resuming an unfinished process as we did at Station 9.

There's another way to check. Replace `return GetPid() == 2 ? 1 : 0;` at the end of the temporary `shell.cpp` with `return 0;`, then type `cmake --build build-12 --target run` again. This time all I saw was one table.

```text
pid state name
1 waiting init
2 running shell
all processes reaped, free pages: 256
```

This time `init` got zero from its wait, so it returned zero too. We never created process 3. The scheduling loop couldn't find a ready process or one waiting for the serial port, and only then did we get to check the process table and page count. If you'd like to try the restart again, restore the condition we just changed. We're replacing the entire temporary `shell.cpp` in the next article anyway, so you can carry on with either version.

## Actually Giving shell Process ID 1

Now that we can have `init` restart `shell`, I'd also like to show you what happens with the simpler approach we mentioned at the beginning. It's the same 1 returned by the program itself. When we put that program first at boot, where exactly does the kernel decide it doesn't get another go?

Make a copy under `lab` so we don't change the `init` we'll need later. If you've used the directory before, give the experiment a different name.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/direct-shell && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/direct-shell/
cd ~/cppos-lab/lab/direct-shell
pwd
```

In the copy's `KernelMain`, change the name to start to `"shell"` and keep the original build list. `Main` in the temporary `shell` should still call `Ps()`, but change the end to `return 1;`. We can't test `GetPid() == 2` anymore because `shell` is no longer process 2.

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target run
```

```text
pid state name
1 running shell
panic: initial process failed
```

We definitely built `init` in too, yet you can't see it in the process table. What we put in the in-memory directory is a program image. It won't have a place in the process table until somebody starts it. Now there's no other process responsible for collecting the exit code from process 1, so it's up to the kernel alone to decide what to do.

Open `kernel/core/dispatch.cpp` and find `case Call::kExit:`, which handles exit. Let's substitute the IDs from our two runs of `shell` into `Require` one at a time.

The first time, we had `init` start `shell`. The child's ID of 2 didn't equal `process::kInitPid`, so the condition on the left was true and the child could pass the check even when it returned 1. Now we've given `shell` ID 1. The left side is false, and the right side requires the low eight bits of the exit code to be all zeros. We gave it a 1, of all things, so the check fails. See if you can find anywhere the kernel checked whether the program was named `"init"` or `"shell"`. What it checks is the process ID.

Type `cd ~/cppos-lab/mine` to go back to the project you wrote by hand and confirm that `boot/kernel.cpp` still starts `init`. We'll need it to report errors in the experiments that follow, so let's not keep editing in `direct-shell`.

## Who Reports a Misspelled Name

I'd like you to compare two errors that are easy to mix up. Keep the names in the build list unchanged and temporarily change just `Spawn("shell")` in `user/system/init.cpp` to `Spawn("shlel")`. Type `cmake --build build-12 --target run` again.

```text
init: cannot start shell
panic: initial process failed
```

Look at the opening `init: cannot start shell`. The fact that it can print this tells us process 1 is already running. It just couldn't find the program it was trying to start. Only once `init` hands back 1 does the check for `kExit` in `Kernel::system_call` discover that it's the initial process exiting and the exit code isn't zero. Then we get the second message. Change `shlel` back to `shell`.

This time go to `boot/kernel.cpp` and temporarily replace `run("init")` with the old `run("parent")`. We already took `parent` off the build list above. When I ran the same command again, all I got was `panic: initial process`. Did you notice the missing `failed` at the end? We didn't even pass the check for starting the initial process, so we didn't get a single user program running. Restore the name to `init`, rebuild, and wait until you see the final 256 pages before going on.

::: warning
Here we tested restarting by executing `return 1` normally. If a user program accesses a bad address, you'll still see `run_slice` report `unexpected user trap` at this point. `init` won't get a corresponding exit code at all. When we [handle user program exceptions at the next station](../ch13-isolation/index.md), we'll see how to keep the other processes running after an access fault. Don't extrapolate from our `init`, which waits only for its own child, to how Linux manages orphan processes either. They do different jobs. <RefLink :id="1" preview="Linux waitpid documentation on waiting, reaping, and orphan processes." />
:::

For now, use `run`. Don't use the previous station's `check` to look for `file round-trip ok`. The program that used to print it is no longer in the directory. In the next article we'll [have shell print the prompt](./04-prompt.md). Once we've written the command loop, we can replace the automated test with one willing to send it some input too.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="Linux man-pages" title="wait, waitpid, waitid" url="https://man7.org/linux/man-pages/man2/waitpid.2.html" />
</ReferenceCard>
