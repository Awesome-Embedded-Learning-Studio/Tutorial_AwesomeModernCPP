---
title: "Looking Up Programs in the Directory When Starting a Process"
description: "We put the directory in Kernel, register kPrograms at boot, change the lookup paths for the initial process and user Spawn, and give hello a name that exists only in the directory."
chapter: 10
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
  source: documents/vol8-domains/operating-system/cppos/ch10-ramfs/03-spawn.md
  source_hash: 38e57f5ba83c414c9c554571418b4fe39b2c46dc33424e188f5d1b6b4dcc8b39
  translated_at: '2026-12-29T06:20:05+00:00'
  engine: anthropic
  token_count: 2430
---

# Looking Up Programs in the Directory When Starting a Process

Last time we gave the same contents several names on Linux. Now I'd like to give `hello` another name, `hi`. We won't create `hi.cpp`, so naturally there won't be a `hi.elf` for the kernel to load. If we have the parent execute `Spawn("hi")`, can we still get `hello from user` on the serial console?

I have an ulterior motive for this experiment. Suppose we finish the code today, reboot, and all the original programs run just fine. How do you know the kernel has actually switched to asking the `RamFs` we just wrote? `kPrograms` is still right there. If we forgot to replace one call to `find_image` and the names we normally use happen to be in both places, it might be quite a while before we noticed the omission.

## Who should keep the directory

Open `boot/kernel.cpp`. We used just this one line in `KernelMain` to start the entire system:

```cpp
Kernel{}.run("parent");
```

Our first directory lookup is for `parent` in `run`. When `parent` wants to start `worker`, we'll need to look in the same directory again. What if we wrote a separate function for registration at boot and defined an ordinary local variable `RamFs files;` inside it? The moment we returned after registering the last program, we'd lose the entire directory.

Of course we could make the directory a local variable in `run`, but `system_call` needs it too. We'd have to find a way to pass it all the way down. I'll just put it alongside the process table. Look at that temporary `Kernel` object. In C++23 it lives until the end of the full-expression containing this call. We can use both its members as long as `run` hasn't finished scheduling all the processes. By the time it returns, we're ready to shut down anyway. <RefLink :id="1" preview="Destruction of C++ temporary objects at the end of a full-expression." />

Go back to the terminal and keep working on the C++23 project from the last two articles. The `grep` below will help us find the places still using the old name length.

```bash
cd ~/cppos-lab/mine
grep -rnE 'process::kNameSize|kNameSize.*16|find_image' kernel test
```

We have `kernel/core/dispatch.hpp` open now. Look at `files_` below. Like the process table, it's a member of `Kernel`. We've included the directory header at the top and added `mount_programs` for registration at boot. All the original function declarations are still there.

```cpp
#pragma once

#include "kernel/fs/ramfs.hpp"
#include "kernel/process/process.hpp"

class Kernel {
public:
    void run(const char* initial);

private:
    void               mount_programs();
    [[nodiscard]] long spawn(const Process& caller);
    void               system_call(Process& caller);
    void               run_slice(Process& current);

    RamFs     files_;
    Processes tasks_;
};
```

Look again at the `kNameSize` we just found. Open `kernel/process/process_config.h`. Why is there another 16 in here? If the directory can someday store names of 24 bytes but the process table only allows 16 bytes, we'll have programs that `ls` can list but that we can't start. Delete just this line:

```cpp
inline constexpr size_t kNameSize = 16;
```

Don't change `kArgumentSize` along with it. Even if you pass a very long piece of text to `hi`, the program's name is still only two letters long.

Open `kernel/process/process.hpp` and add this line immediately after `trap.hpp`:

```cpp
#include "kernel/fs/fs_config.h"
```

Change the array length of the last member of `Process` to come from the directory configuration too:

```cpp
char name[fs::kNameSize]{};
```

We still need a copy of the name here. In a moment the string the kernel reads from user space will live only in a local array, and by the time `spawn` returns, the process may not have had even one turn to run. Later, `ps` will print the name the process kept for itself.

Open `test/process.cpp` too and add the same `#include` before the one for `page_config.h`. Scroll down to `unpublished_process`. We used 16 letters to try a launch that should fail, then 15 for one that should succeed. All we're changing now is the name of the constant used to calculate the lengths. Keep these two lines in their respective original positions and leave the tests between them alone.

```cpp
const std::string kTooLong(fs::kNameSize, 'x');
const std::string kLongest(fs::kNameSize - 1, 'x');
```

::: warning
Don't replace the entire `test/process.cpp` with the one from the reference project. Remember [the experiment at Station 8 where we had a sibling try to wait](../ch08-wait/05-reap.md)? In `wait_order` we checked the ID of the first child, then immediately had it wait for the second. See if this code is still there:

```cpp
    Check(first->pid == kFirst);
    tasks.wait(*first, kSecond);
    Check(first->state == State::kRunning);
    Check(first->context.args.first == UINTPTR_MAX);
    Check(parent->state == State::kWaiting && parent->waiting_for == kSecond);
```

We added the last four lines ourselves. You won't find them in the reference project, so it's normal to see this difference when you compare with `diff`.
:::

## Read the whole table at boot and use only the directory from then on

Open `kernel/core/dispatch.cpp`. We can remove the direct include of `kernel/process/elf.hpp` now. But don't remove `kernel/process/program.hpp`. We still need to read the `Program` records the assembly provides. Add these two lines below the one that includes `timer.hpp`:

```cpp
#include "kernel/fs/fs_config.h"
#include "kernel/fs/ramfs.hpp"
```

Look further down. We still need the declaration of the program table:

```cpp
extern "C" const Program kPrograms[];
```

Look at the anonymous namespace after the declaration. All it contains is `find_image`. Delete everything from `namespace {` through the matching closing brace and write this function in its place:

```cpp
void Kernel::mount_programs() {
    for (const auto* program = kPrograms; program->name; ++program) {
        Require(files_.mount(program->name, program->image), "image directory");
    }
}
```

We still use a null pointer to mark the end of the table and advance by one whole `Program` on each iteration. This time we can't stop early when we find the first valid program. Even if `parent` comes first, another program with the same name could still follow. If even one registration fails, you'll see `Require` print `panic: image directory`, then the system will shut down. We don't remove the entries we already registered one by one here. We haven't even created the first user process yet, so nobody is going to keep using programs from the directory.

Look further down and replace all of the old `Kernel::spawn` with this version. Leave `case Call::kSpawn` in `system_call` alone, so user programs still make the call the same way.

```cpp
long Kernel::spawn(const Process& caller) {
    char        name[fs::kNameSize];
    char        arguments[process::kArgumentSize];
    const auto& args = caller.context.args;
    if (!caller.space.string(name, args.first, sizeof(name)) ||
        !caller.space.string(arguments, args.second, sizeof(arguments))) {
        return -1;
    }
    return tasks_.spawn(caller.pid, files_.find(name), name, arguments);
}
```

Read `args.first` as an address from the user program's point of view. The caller says this is the address of the name. But we're running kernel code now. What makes us think we can read the caller's letters just by using that number? We still need `caller.space.string` to read through the caller's page tables. We fetch one byte at a time and stop when we reach zero. If the first few letters of the name are squeezed in at the end of a page and the next page isn't mapped, reading the first byte of the next page fails. We won't even look in the directory.

What if you give us sixteen letters and we can read all of them along with the zero that follows? We only reserved sixteen positions for `name`. Reading the last letter fills the array. Since we haven't read the terminating zero, `string` will still report a failed read. By the time the name reaches `valid_name`, we can already read the whole string from start to finish in the kernel. Its job is to check things like whether there's a slash in the name.

What if you give us a valid name, `missing`, that just isn't in the directory? Look at the last line. We haven't even written an `if` here. `files_.find` hands back an empty `Image`. If the process table finds a free slot, it passes that lookup result to `LoadUser`. Then `ParseElf` can't even get the 64 bytes it needs for the file header, so naturally we won't create a new address space. This is where those three bytes we used last time fail the check too. For a look at the layout of an ELF header and its loadable segments, turn back to the Station 5 code. <RefLink :id="2" preview="Identification, entry address, and program header table location in an ELF header." />

Go back to `Processes::spawn`. When do we increment the next process ID? Only after `publish` succeeds. On failure there's no new schedulable record in the process table. The caller gets `-1` and can try again with another name. A registration failure at boot meant shutting down. Why are we so much more forgiving this time? Because it's a single request from the user that's failed, and we still need to let the parent go back and keep running.

## Who starts parent when it has no parent of its own

Find `Kernel::run` at the end of the file and replace it with the following version. I've included the check on reclaimed pages further down too, so we don't get the opening lines right and forget to keep the check from Station 9.

```cpp
void Kernel::run(const char* initial) {
    mount_programs();
    Require(
        tasks_.spawn(process::kNoParent, files_.find(initial), initial, "") == process::kInitPid,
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

See how `initial` is the `"parent"` we passed in from `KernelMain` at the start? We haven't even created the first user process yet, so of course there's no `caller.space` to read from. We pass the kernel's own string straight to `files_.find`. Look at the first argument to `spawn` too. We use `kNoParent` to indicate that it has no parent. Once `spawn` returns, we also check that the new process's ID is 1. Put `mount_programs()` after `Require` and the very first lookup will be in an empty directory. You'll see `panic: initial process`.

We still have to let the linker find the functions we just wrote. Open `CMakeLists.txt` in the root directory and look for `set(PORTABLE_SOURCES`. Scroll down to `process.cpp` and move the closing parenthesis at the end to the line we're adding. Since the directory implementation doesn't need the serial port, we can use it on both Linux and RISC-V.

```cmake
    kernel/process/process.cpp
    kernel/fs/ramfs.cpp)
```

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
tail -n 5 build-10/kernel.elf.serial.log
```

We haven't added any new commands this time, so you should see these familiar lines from Station 9 at the end:

```text
busy: begin
mark: running
busy: end
test: both children exited
all processes reaped, free pages: 256
```

If the linker reports `undefined symbol`, check which function follows it. If `RamFs::mount` or `RamFs::find` is missing, double-check those two lines and the position of the closing parenthesis. We haven't written `list` yet, but nothing calls it either, so we don't need to make up a dummy return value for it just yet.

## Try hi, a name that exists only in the directory

We'll set aside a separate copy of the source for this experiment because we'll keep working in `mine` in the next article. Type the following commands in the terminal. If the `alias` directory already exists, choose another name and change the places that use it below too.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/alias && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/alias/
cd ~/cppos-lab/lab/alias
pwd
```

Make sure the directory ends in `lab/alias`, then edit `kernel/core/dispatch.cpp` in the copy. Add this line in `mount_programs`, right after the closing brace of the `for` loop. Don't put it inside the loop. We need to wait until `hello` has been registered before we look it up.

```cpp
    Require(files_.mount("hi", files_.find("hello")), "alias");
```

Now open `user/diagnostics/parent.cpp` in the copy and find the `Spawn` that starts `hello`. Change just the argument `"hello"` to `"hi"`, then use the same boot test to see whether the output still matches the original.

```bash
cd ~/cppos-lab/lab/alias
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
grep -a 'hello from user' build-10/kernel.elf.serial.log
grep 'name_hi:' build-10/kernel-programs/images.S || echo 'no name_hi in images.S'
```

Here's what I got from the last two commands:

```text
hello from user
no name_hi in images.S
```

Now that's interesting. You can't find `hi` in the assembly, yet the parent used it to run `hello`. If you saw `panic: alias`, check whether you added the line too early. If registration succeeded but `Spawn` in the parent failed, go back and see whether the last line of `Kernel::spawn` still calls the old lookup function.

When you're done, type `cd ~/cppos-lab/mine` to come back. Let's [write ls](./04-ls.md) in the project without `hi`. This time we can finally ask the running kernel itself to read out the names we've registered.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="Lifetime: temporary object lifetime" url="https://en.cppreference.com/w/cpp/language/lifetime.html" />
<ReferenceItem :id="2" author="System V ABI" title="ELF Header" url="https://gabi.xinuos.com/elf/02-eheader.html" />
</ReferenceCard>
