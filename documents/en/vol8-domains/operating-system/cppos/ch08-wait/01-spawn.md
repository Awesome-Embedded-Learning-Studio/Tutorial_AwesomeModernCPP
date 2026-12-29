---
title: "Starting a Child Process with Spawn"
description: "We take a cue from Bash background processes, write parent and Spawn in cppos, and pass the program name and its argument from user space to the kernel."
chapter: 8
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch08-wait/01-spawn.md
  source_hash: 309880cdc33cf6407e6ffaf982e81d07a5e9c8f96ab9d37fb29a8c8428567382
  translated_at: '2026-12-29T06:06:48+00:00'
  engine: anthropic
  token_count: 2535
---

# Starting a Child Process with Spawn

Back when we wrote [our first C++ program](../../../../vol1-fundamentals/ch00/03-first-program.md), we put `return 0` at the end of `main`. If you'd asked me then how we knew the program really did return zero, I'd probably have asked you to type one more command in the terminal: `echo $?`.

Now that we're writing an operating system, though, we really ought to ask one more question. That program has already exited. Even the pages it used for its stack have gone back to the page pool. Who do we ask for that number?

## Try it in a terminal

Open a Bash terminal. You can paste the whole block of commands below in one go. If you usually use a different shell, just type `bash` to switch. Let's leave the C++ compiler alone for now and have Bash itself start a little program that returns `37`.

```bash
(exit 37) &
child=$!
printf 'pid = %s\n' "$child"
wait "$child"
printf 'status = %s\n' "$?"
printf 'now = %s\n' "$?"
```

Here are just the lines `printf` printed on my run:

```text
pid = 733728
status = 37
now = 0
```

Your first number will probably be different, and the terminal may show a couple of extra messages about background jobs. We ran `exit 37` inside parentheses, so the process that exited was a child Bash started for us. With the `&` at the end, the original Bash could go on to the next command without waiting for the child to finish. If you type `exit 37` on its own at an interactive prompt and press Enter, it's the Bash you're using that will exit!

Right away, we used `$!` to get the process ID of the job we'd just put in the background and saved it in `child`. Only when we got to `wait` did we use that ID to ask how the process had exited. Notice that we got one number when we started the program and another when we waited for it to exit. If we started two copies of exactly the same program, how would the name alone tell us which one to wait for? That's where the ID we saved comes in.

Where did that final `0` come from? Look back a line. The `printf` that printed `status` finished successfully too. The next time we read `$?`, we got the result of `printf`. If we want to use an exit code later, we need to save it with `status=$?` before the next command changes it. <RefLink :id="3" preview="The Bash manual gives the question mark and the exclamation mark distinct meanings." />

> I tried something else in Bash. I waited twice in a row using the same background job's ID and printed the exit code immediately after each `wait`. To my surprise, I got `37` both times. We're using a Bash builtin here, so we can't infer how many exit records the kernel kept for that process. At the end of this station we'll test our own system call directly.

## Can one executable give us two return values

Let's try it with a C++23 program. Make a new experiment directory in the terminal, separate from `mine`, where we usually write the kernel. If the name `status` is already taken, pick another name for the directory below.

```bash
mkdir -p ~/cppos-lab/lab
mkdir ~/cppos-lab/lab/status
cd ~/cppos-lab/lab/status
```

All I want to know is whether we supplied an extra argument at startup. We won't use the contents of that argument this time, so we only need the type of the second parameter to `main`.

```cpp
int main(int argc, char**) {
    return argc == 1 ? 37 : 38;
}
```

When we type `./status` in the terminal, the program name itself takes up one argument slot, so `argc` is `1`. Add a space and `extra`, and `argc` becomes `2`. Let's put both processes in the background and deliberately collect their exit codes in reverse order.

```bash
cd ~/cppos-lab/lab/status
clang++ -std=c++23 status.cpp -o status
./status &
a=$!
./status extra &
b=$!
wait "$b"
second=$?
wait "$a"
first=$?
printf 'second = %s, first = %s\n' "$second" "$first"
```

```text
second = 38, first = 37
```

We only compiled once, and there's just one executable called `status` on disk. If we set aside a spot in that file for an exit code, the last process to exit would overwrite the previous result. Yet we got `38` with `b`, then went back and got the original `37` with `a`. We did something very similar at the last station when we saved separate sets of registers for the two copies of `worker`.

If you move `a=$!` past the second launch, both `a` and `b` will get the ID of the most recent process we put in the background. If your results differ from mine, try printing the two IDs and comparing them. Find `wait "$b"` and add this line right above it:

```bash
printf 'a=%s b=%s\n' "$a" "$b"
```

If Bash tells you the process you're waiting for isn't its child, check whether you switched terminals along the way. Even if you type exactly the same number in a new window, it's a different Bash asking to wait.

One more thing to watch for: `second` comes first in the output because we deliberately put it at the start of the `printf` format string. Even the order of the two `wait` commands only tells us the order in which we collected the values. I can't tell which process finished first. In our own kernel we'll be able to add a print at the point of exit too, and see both orders for ourselves.

## Let a user program choose what to start

Go back to the project from the last station and open the file where we wrote the scheduling loop:

```bash
cd ~/cppos-lab/mine
```

Scroll to the definition of `Kernel::run`. This is where we hardcoded both `"A"` and `"B"` last time. Now even if all you want is to run `hello` once, you have to come back and edit the kernel. I'd like ordinary user code to decide which program to run and what argument to pass it.

We'll call the process making the request the parent, and the one the kernel creates at its request the child. For instance, the `parent` we're about to write will be the parent of `worker`. If one day you have `worker` request a copy of `hello`, `worker` in turn becomes the parent of `hello`. Don't go by filenames to tell whose parent is whose.

We'll call this request `Spawn`. If you come across `posix_spawn` in a Linux program, you'll see the same idea of letting the caller specify a program image for a new child process. The POSIX interface, though, gives you the process ID through a pointer and lets you pass a list of arguments and environment variables. All we have is the kernel's existing program table. We look up an image by name and pass just one string to `Main`. So I've made `Spawn` return the new ID directly. <RefLink :id="1" preview="Compare the pid argument, executable path, and return value of posix_spawn." />

If you've just switched computers, get the tools on [the checklist on the home page](../index.md#动手之前要备好的工具). We'll keep using [the bare-metal headers from Station 2](../ch02-frames/01-headers.md) and check that the program from the last station still runs.

Save and exit the editor. We'll build in a new directory, `build-08`.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-08 -G Ninja -DBUILD_TESTING=ON
cmake --build build-08 --target check
```

You should see `host.process` and both `rv64` tests pass.

## Build parent

Let's pick a number for this call. Open `kernel/abi/syscall.hpp`, the header shared by the kernel and user programs:

Find the definition of `Call` and insert the following enumerator between `kYield` and `kInvalid`. Don't forget the trailing comma.

```cpp
    kSpawn = 4,
```

Next, open `user/runtime/runtime.hpp`. Add this after the declaration of `GetPid`:

```cpp
long Spawn(const char* name, const char* args = "");
```

I deliberately made the default value of the second parameter an empty string. When we want to give `worker` a name, we write `Spawn("worker", "child")`. For `hello`, which doesn't need an argument, `Spawn("hello")` is enough. Even though there's nothing to print in that string, the kernel can still read a terminating zero byte at the address it points to. If we passed a null pointer, the kernel couldn't even read that zero.

Open `user/runtime/runtime.cpp` and write the definition after the body of `GetPid`. We don't repeat the default value here.

```cpp
long Spawn(const char* name, const char* args) {
    return rv64::Invoke(Call::kSpawn, reinterpret_cast<uintptr_t>(name),
                        reinterpret_cast<uintptr_t>(args));
}
```

Compare this with the original `Write`. `Write` gave the kernel an address and a length. This time we're giving it two addresses. Here `reinterpret_cast` turns pointers into values that fit in integer registers. We haven't copied so much as a byte yet, though. All the characters in both strings are still in the parent process.

Follow `rv64::Invoke` a little further. On entry to `EnvironmentCall`, `a0` and `a1` hold the two addresses, while the system call number is still in the fourth argument register, `a3`. Look in `kernel/device/rv64/cpu.S`. The number that `mv a7, a3` moves this time is `4`. We don't trap from user mode into the kernel until we execute `ecall`. <RefLink :id="2" preview="Executing ECALL in user mode raises an environment call exception." />

Now create `user/diagnostics/parent.cpp` and let's try `hello`. I'd also like to see what happens if we pass a name that doesn't exist.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    if (Spawn("missing") != -1) {
        return 1;
    }
    const long kHello = Spawn("hello");
    if (kHello <= 0) {
        return 1;
    }
    Print("parent: spawned\n");
    if (Yield() != 0) {
        return 1;
    }
    Print("parent: resumed\n");
    return 0;
}
```

We haven't written the wait operation yet, so how do we get `hello` to run? We wrote `Yield` at the last station. Once `parent` calls it to give up the CPU, `hello` gets a chance to run next. But when `parent` runs again, can we take it for granted that the child has finished?

Open `cmake/rv64.cmake` and find the two user programs we listed in `foreach` last time. Insert our new `parent` between them, leaving the closing parenthesis after `worker.cpp`:

```cmake
foreach(source IN ITEMS
        user/commands/hello.cpp
        user/diagnostics/parent.cpp
        user/diagnostics/worker.cpp)
```

In the terminal, build just the new program:

```bash
cd ~/cppos-lab/mine
cmake --build build-08 --target kernel_app_parent
ls build-08/kernel-programs/parent.elf
llvm-objdump -d build-08/kernel-programs/parent.elf | grep -A1 ecall
```

You can see `ret` after `ecall`. Our user program can now make the request. Does the kernel know what to do with that `4`? Nobody checked that for us when we linked the user program.

If you can't even find `kernel_app_parent`, check the line you added to `foreach` and rerun `cmake -S . -B build-08` after fixing it. If the linker can't find the definition of `Spawn`, compare the types of the two `const char*` parameters. Did we end up declaring one function and defining another?

## Can the kernel look up a program using that address directly

Remember our experiment where two processes used the same virtual address? Switch page tables and the same number can point to a different physical page. The `"hello"` we want to read is in the address space of `parent`. If we turn the number we just received straight back into a pointer and pass it to `find_image`, `*right` there will use whatever address translation the kernel has in effect at that moment.

We wrote a `string` function for `Space` a while back. Give it a virtual address in the parent, and it follows the parent's page tables to read the bytes into an array the kernel supplies. Open `kernel/core/dispatch.hpp`, find `system_call` under `private:` in `Kernel`, and put this declaration just before it:

```cpp
    [[nodiscard]] long spawn(const Process& caller);
```

Back in `kernel/core/dispatch.cpp`, find the anonymous namespace containing `find_image`. Write the function definition after the closing brace of that namespace, just before the existing `Kernel::system_call`:

```cpp
long Kernel::spawn(const Process& caller) {
    char        name[process::kNameSize];
    char        arguments[process::kArgumentSize];
    const auto& args = caller.context.args;
    if (!caller.space.string(name, args.first, sizeof(name)) ||
        !caller.space.string(arguments, args.second, sizeof(arguments))) {
        return -1;
    }
    return tasks_.spawn(caller.pid, find_image(name), name, arguments);
}
```

Take a close look at `sizeof(name)`. We've allowed just 16 bytes for the name. If all 16 positions are filled with letters, where can `Space::string` look for the terminating zero? It returns `false` when it runs out of array space, so we have to reject the request even if byte 17 happens to be zero. The argument array holds 128 bytes, and we need to reserve a spot for the terminator there too.

There's another way this can fail. `Space::string` reads just one byte at a time. Even if all the earlier reads succeeded, a single unreadable byte after we cross a page boundary means this `Spawn` must return `-1`.

::: warning
We can't build the whole kernel just yet. Count the arguments on the last line. The `Processes::spawn` from the last station took only three, and this time I've added `caller.pid` at the front. The `switch` doesn't handle the new enumerator yet either. If your editor builds automatically on every save, you can change the target to `kernel_app_parent` for now.
:::

Only once we've read both strings do we let `find_image(name)` look for the program. What about the `"missing"` we deliberately passed in at the start? Follow the search to the end of the program table and `find_image` returns an empty `Image`. Now we need to see whether this failed load uses up the process ID we had in mind for `hello`. Let's [add a parent column to the process table](./02-parent.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="The Open Group" title="POSIX.1-2024: posix_spawn, posix_spawnp" url="https://pubs.opengroup.org/onlinepubs/9799919799/functions/posix_spawn.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
<ReferenceItem :id="3" author="GNU Bash" title="Special Parameters" url="https://www.gnu.org/software/bash/manual/html_node/Special-Parameters.html" />
</ReferenceCard>
