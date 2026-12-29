---
title: "Why exit Brings Back the Prompt One Time and Shuts Down the Next"
description: "We run check once in each shell, outer and inner, count the waiting parents, then trace what happens after the last exit as init exits, the kernel returns pages to the pool, and the firmware shuts the system down."
chapter: 13
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch13-isolation/07-exit.md
  source_hash: 93932eb71ae35e293c5c41dad6f2ec227f388edcb9a7c22f6b1110f409a28259
  translated_at: '2026-12-29T06:25:42+00:00'
  engine: anthropic
  token_count: 2363
---

# Why exit Brings Back the Prompt One Time and Shuts Down the Next

Have you ever typed `shell` at `cppos>`? Since we wrote the shell at Station 12, the way we've probably seen it started most often is `Spawn("shell")` in `init`. But last time we also saw `shell` in the output of `ls`, right alongside `hello`, which we can start by name. So we ought to be able to call up another shell from inside the shell, shouldn't we?

When I tried it, all I got over the serial port was one more identical prompt. More interestingly, I typed `exit` next and got yet another prompt. If I leave out all the programs we ran in between, can you tell from these few lines which shell is waiting for us?

```text
cppos> shell
cppos> exit
cppos>
```

Let's bring out both the `check` we finished last time and the `ps` we wrote at Station 10. I'd like you to look at the process table once in each shell, inside and out. Once the inner shell has finished, we'll see who hasn't exited yet on the outside.

## Room for Five Children Outside, Only Four Inside

Go back to `mine` and make sure you're in the project where you finished `check` last time. We're still using our own `build-13`. There's no need to rebuild the code in the reference project.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-13 -G Ninja -DBUILD_TESTING=ON
cmake --build build-13 --target run
```

At the first `cppos>` after boot, type `ls`, `check`, and `shell`, in that order. Once the new prompt appears, type `ps` and `check`. I haven't even typed `exit` yet, and here's what I've already got in my terminal:

```text
cppos> ls
busy cat check fault hello init ls mark mem ps shell test write sample
cppos> check
child slots: 5
check: ok
cppos> shell
cppos> ps
pid state name
1 waiting init
2 waiting shell
42 waiting shell
43 running ps
cppos> check
child slots: 4
check: ok
```

Look at the directory listing. `shell` appears just once. But in the process table there are two processes named `shell`, 2 and 42. And how come they're both waiting? We had process 2 start process 42, so 2 stopped in `Wait(42)`. It was process 42 that read the `ps` we just typed. Once it started `ps`, it was its own turn to wait in `Wait(43)`. Look a little farther up and you'll find `init`, process 1. All this time it's been waiting for process 2, the one it created directly.

You might be wondering how we got all the way up to 43 when I only asked you to type a handful of commands. Let's count. At boot, `init` and the outer shell took 1 and 2, `ls` got 3, and the first `check` got 4. The five children it created in one go took us up to 9, and the extra `Spawn` failed. Look at the `kPublished ? next_pid_++ : -1` that `Processes::spawn` returns. We only use up the ID in `next_pid_` when a new process actually makes it into the table. So the next 32 rounds of reusing free slots got IDs 10 through 41. And when we typed `shell` next, the new process got 42.

There were four processes when `ps` listed itself. Once `ps` exited and we typed `check` instead, the extra process in the table was still the inner shell. Another slot simply changed hands from `ps` to `check`. Subtract `init`, the two shells, and `check` itself from the eight slots in the process table, and that leaves exactly four for its children. If we'd insisted on getting five children in `ChildBatch::run()` last time, we wouldn't have seen the `check: ok` below it this time.

Think about that `child slots: 4` again. If we take it to mean the page pool only has enough pages to start four processes, we're mixing up two different things. An exit status the parent hasn't collected yet also takes up a process table slot, even when the address space has already been released. In this experiment we deliberately changed how many processes stay in the table. We'll go back outside and check the remaining pages again in a moment.

## Type exit Just Once

Type `exit` at the prompt we just got. When the next `cppos>` appears, type `ps` and then `mem`. Here are the next few lines of the same session:

```text
cppos> exit
cppos> ps
pid state name
1 waiting init
2 waiting shell
81 running ps
cppos> mem
free pages: 226
```

See how 42 is gone and the original 2 is still there? While we're at it, let's check the arithmetic for 81 too. Inside, `ps` got 43, then `check` got 44, and its four children got 45 through 48. Another 32 children took us to 80. The shell handled the intervening `exit` itself, so it didn't use up the 81 we needed for our next `ps`. If you typed a few extra commands along the way, don't take my 81 as the number to aim for. What matters is which ID is still there and which one has disappeared.

By the time we printed `free pages: 226`, `ps` had already exited and the program we were running was `mem`. Remember [the pages we counted for the page tables at Station 10](../ch10-ramfs/06-mem.md)? Back then we counted `parent` and `mem`. This time we have to count `init`, the outer shell, and `mem`. In my build those programs used 30 pages between them, leaving 226 available. If you use a different compiler or add more data to the shell, you'll have to do the arithmetic from your own program headers. The requirement to give back every last page at shutdown hasn't changed.

## Which Function Actually Returned Zero

We're still in the outermost shell. Type `exit` once more now. Here's what I got this time:

```text
cppos> exit
all processes reaped, free pages: 256
```

Now we can get back to the source code in the terminal. Let's follow the path from the user program's `Main` all the way to that `Shutdown` we wrote at the beginning. You can use the following commands to bring up the relevant code and save yourself a lot of jumping around in the editor.

```bash
cd ~/cppos-lab/mine
grep -nE 'matches\("exit"\)|!execute|cppos> ' user/system/shell.cpp
grep -nE 'Spawn|Wait|kStatus|restarting' user/system/init.cpp
grep -nE 'Exit|Main|Shutdown|run\(' boot/user.cpp boot/kernel.cpp
grep -nE 'poll_console|tasks_.reader|unreaped|leaked|all processes' kernel/core/dispatch.cpp
```

Find `command.matches("exit")` in `Shell::execute`, where we check the command name. What we typed was exactly `exit`, so next we hit `return false;`. Who gets that `false`?

Now look for `if (!execute())` in `Shell::run`. We just got `false`, and the `!` in front takes us into this branch. `run` returns zero straight away, so of course it never reads another line. You won't find any code to start an `exit` program, let alone a request for the kernel to shut down. Only when `Main` hands that zero back to `UserStart` do we get the `Exit(0)` in the startup code. The inner and outer shells both follow this same path.

The difference doesn't show up until we look for the parent in `Processes::finish`. When the inner shell exits, it's the outer shell's `Shell::run_child` that's waiting for it. The parent gets zero, so you don't even see an `exit 0`. Once control returns to the original `execute()` call, the outer `Shell::run` prints the prompt again. The last `cppos>` you saw inside and the first `cppos>` you saw on the way out actually came from two different calls to `Shell::run`.

Once the outer shell exits too, it's `init` that gets the zero. Let's look again at this check we left in `user/system/init.cpp` at Station 12. You don't need to change it:

```cpp
const long kStatus = Wait(kPid);
if (kStatus <= 0) {
    return kStatus < 0 ? 1 : 0;
}
Print("init: restarting shell\n");
```

This time `kStatus` is exactly zero, so `init` itself returns zero too. Only if we got a positive number would we see the restart message and go back to the top of the loop to create another shell. If `Wait` itself failed, `init` would return 1, and the `Require` in the kernel that checks the initial process's result would report an error.

Now let's follow the code down to `Kernel::run`. Don't forget the `reader()` we added at Station 12. Having no ready process can simply mean the shell is waiting for you to type the next character, in which case we still have to let the processor wait for the next interrupt. This time the outermost shell and `init` have both exited. Only now, with no process waiting for input and none ready to run, do we reach `break`.

Can we shut down as soon as we're out of the loop? I've left two more `Require` checks here. We have to go through the process table slot by slot to make sure each one is back to `kFree`, then see if `Pages::self().available()` is back to its original 256. Leave a single child unreaped or forget to return even one page, and you won't see the line below reporting 256.

Finally, open `boot/kernel.cpp` and compare it with `KernelMain` at Station 1. After all this time, would you believe the body of `KernelMain` is still just two lines long? Back then we called `Shutdown()` as soon as we'd printed `cppos: supervisor online`. Now we wait for `Kernel{}.run("init")` to return before we call `Shutdown()` to ask the firmware to shut down. As for the `exit` you typed in user mode, the shell was done handling that back in `execute()`.

## Keeping a Test That Goes In and Comes Back Out Every Time

Open `test/boot.cmake`. Last time we added a `step(check ...)` after `write ninth x`. Replace everything from that new line through the final `step(exit ...)` with the following block. The inner `check` takes the place of the two commands `hello` and `cat probe` that used to follow `step(shell)`. We'll still check that we can read `probe` in the outer shell.

```cmake
step(check "child slots: 5" "check: ok")
step("cat probe" "keep\n")
step(shell)
step(check "child slots: 4" "check: ok")
step(exit)
step(mem "free pages:")
step(exit "all processes reaped, free pages: 256")
```

Our `step(exit)` doesn't require the command itself to print anything. How do we know we can still enter commands after it exits? Look at the `step(mem ...)` that follows. `test/console.cmake` won't send the `mem` we want to run until another `"cppos> "` appears in the log. If we shut down as soon as the inner shell exits, that new prompt will never arrive. To identify exactly which shell reads the next command, we still need the `ps` we ran by hand earlier.

You can also look at the two `COMMAND` entries inside `execute_process`. CMake connects the first process's standard output to the second process's standard input. That lets the sending script wait for a prompt before sending the next line to QEMU. We also need `RESULTS_VARIABLE` to check the exit statuses on both sides. If we looked at just the last process, we'd miss the sending script. <RefLink :id="1" preview="Pipelines and multiple return values in CMake's execute_process." />

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target check
tail -n 14 build-13/kernel.elf.serial.log
tail -n 14 build-13/kernel_ubsan.elf.serial.log
```

All six host tests and both QEMU boot tests passed for me. Here's an excerpt from the end of the regular kernel's serial log. You can also check how many pages the kernel with runtime checks returned at the end. This time it's the script typing the commands, so it didn't stop to ask `ps` twice along the way as we did by hand.

```text
cppos> check
child slots: 5
check: ok
cppos> cat probe
keep
cppos> shell
cppos> check
child slots: 4
check: ok
cppos> exit
cppos> mem
free pages: 226
cppos> exit
all processes reaped, free pages: 256
```

::: warning
If you still see 5 in the inner shell, boot again with `run`. As soon as you type `shell`, use `ps` to see if there are two shells in the table. If all you get is `exit 37` with no count, make sure you didn't pass an argument to `check`. Otherwise it'll take the child's branch.

If you get a new prompt after both `exit` commands, try another `ps` and count the shells to see if you went one level deeper than you meant to. If the automated test timed out, rebuild and try again. Don't take an unfinished log from an earlier run for the result of the new one.
:::

## Back to hello from Volume 1

We left a question open in the [project guide](../index.md). You ran `./hello` in a terminal, the program printed just `Hello, C++!`, and there you were, able to type commands again on the next line. When we wrote `hello.cpp`, where exactly did we tell it to put the prompt back?

You're welcome to look in `user/commands/hello.cpp` now. I certainly didn't put it there. In cppos we changed the text `hello` prints to `hello from user`, but the `cppos>` below it still has to come from the shell waiting for it outside. Even if we replace `hello` with a `fault` that never even makes it to a normal return from `Main`, as long as the kernel hands back the child's result, the shell can still read the next line you type once `Wait` returns.

If you run `cmake --build build-13 --target run` again now, try typing `hello` at the very first `cppos>` after boot. By the time the prompt reappears below it, we've made a round trip through the code we've been writing since Station 1. As for why you can type commands in the terminal again after that last `exit`, have a look at the prompt in front of you now. Is it still the `cppos>` we wrote?

<ReferenceCard title="References">
<ReferenceItem :id="1" author="Kitware" title="CMake execute_process" url="https://cmake.org/cmake/help/latest/command/execute_process.html" />
</ReferenceCard>
