---
title: "The Parent Starts mem: Where Did Twenty Pages Go"
description: "We add a user-mode query for the page pool, count the pages in use from the ELF loadable segments and Sv39 page tables, then have the parent ask directly."
chapter: 10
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
  source: documents/vol8-domains/operating-system/cppos/ch10-ramfs/06-mem.md
  source_hash: b949b55a42b447ffc6660360f7edfb08413769af2cce7455b67e53554f7382f1
  translated_at: '2026-12-29T06:20:27+00:00'
  engine: anthropic
  token_count: 2647
---

# The Parent Starts mem: Where Did Twenty Pages Go

Over the last few stations, every time we scrolled to the end of the serial output we could read this line:

```text
all processes reaped, free pages: 256
```

I've kept asking you to watch that final `256`. If we were even one page short, we'd have to go back and find out where we forgot to give it back. But by the time that line prints, every process we went to all that trouble to create is gone. If we check while `parent` is still running, can we tell how many pages one process actually uses?

Let's follow the pattern of `ps` and write a little program called `mem` to check the free page count. The parent will start it too. When I tried it, sure enough, we got one more line on the serial console:

```text
free pages: 236
```

Can we say the parent used twenty pages, then? Look at who's asking for the number. Doesn't the `mem` we just wrote need pages of its own?

## Where those 256 pages came from

Go back to the project where we finished `ps` last time. How much memory did we actually ask QEMU to give us at boot? Let's pull up the boot options and then look at the size of the page pool we left at Station 2.

```bash
cd ~/cppos-lab/mine
grep -n -- '-m ' cmake/qemu.cmake
grep -nE 'kPageSize,|kPageCount |kStackPages ' kernel/memory/page_config.h
grep -nE 'available|frames_|allocated_' kernel/memory/pages.hpp
```

Look, the boot options say `-m 128M`. But we've reserved just 256 pages for `frames_` inside the kernel. At 4096 bytes per page, the 1048576 bytes we work out come to exactly 1 MiB. Where did the rest of the memory go? We never wrote a function to discover all the memory QEMU supplies and subtract the portions used by the firmware and kernel. All we did was ask the linker to leave enough space for an array in the kernel.

Open `kernel/memory/pages.cpp` and see what `Pages::self()` returns. We've put just one `g_pages` in there. Whenever we need physical pages for a process, we have to call `take` on that same object. It finds an unused position in `used_`, marks it as used, and increments `allocated_` at the same time. Only when `release` confirms that the address really is the start of a page in use in the pool do we mark the corresponding position free again and subtract one from the count of used pages. So to ask how many pages the pool has left, we don't even have to count the flags in `used_` again:

```cpp
[[nodiscard]] size_t available() const { return memory::kPageCount - allocated_; }
```

You'll find it in `kernel/memory/pages.hpp`. We don't need to write it again. We can't read how much memory the firmware uses here, much less use it to check free memory in the terminal. The `free` you type in a terminal reads Linux's `/proc/meminfo`. Notice how it lists free memory separately from its estimate of memory still available to applications. Here we're only asking how many pages in `frames_` are free. <RefLink :id="1" preview="How the Linux free command reads and interprets memory statistics." />

## Give the parent one last child

Open `kernel/abi/syscall.hpp`. Fill in the number 7 we left open last time and you'll see three consecutive numbers in `Call`:

```cpp
    kPs      = 6,
    kMem     = 7,
    kList    = 8,
```

Open `user/runtime/runtime.hpp` next. Add this line between the declarations of `Ps` and `List`:

```cpp
long Mem();
```

Now open `runtime.cpp` in the same directory. Write the definition in the same position, still using C++23:

```cpp
long Mem() {
    return rv64::Invoke(Call::kMem);
}
```

Let's hook up the call in the kernel. Open `kernel/core/dispatch.cpp`. We're still editing `Kernel::system_call`. Scroll down to the case that handles `kPs`. Once you see its `return;`, write the new case between that and `case Call::kList:`. We already included the headers for `Decimal`, which prints numbers, and for the page pool when we checked the free page count before shutdown.

```cpp
    case Call::kMem:
        Print("free pages: ");
        Decimal(Pages::self().available());
        Print("\n");
        args.first = 0;
        return;
```

Look at the zero we write back at the end. The page count went to the serial console. All we give back to the user program is word that the call succeeded. If you write `long n = Mem();` in a user program and then use the return value to calculate `n * 4096`, the result will always be zero. If we ever want to draw a memory usage bar in user mode, we'll need to change the interface so the kernel gives the page count it calculated back to the caller.

Create `user/commands/mem.cpp`. We'll do what we did for `ps` last time and let the parent receive a child exit code of 0 if the call succeeds.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    return Mem() < 0 ? 1 : 0;
}
```

Next, open `cmake/rv64.cmake`. Find `mark` in `foreach(source IN ITEMS` and add the `mem` we just wrote right next to it. Check the order after the edit:

```cmake
            user/diagnostics/mark.cpp
            user/commands/mem.cpp
            user/diagnostics/parent.cpp
```

Open `user/diagnostics/parent.cpp` and find the `if` in `Main` that runs `ls` and `ps`. Replace everything from this `if` through the final `return 0;`, keeping the closing brace at the end of the function.

```cpp
    if (!run_child("ls") || !run_child("ps") || !run_child("mem") || Spawn("missing") != -1) {
        return 1;
    }
    Print("directory ok\n");
    return 0;
```

You're familiar with the first three calls. Each time we require the program to start and exit normally. Why go out of our way to look for a nonexistent `missing` on the last call? Because all the names we used earlier were in the directory. Suppose we'd written `find` to just pick the first entry whenever it couldn't find a name. None of those three calls would catch the problem. I'm deliberately giving it a valid but unregistered name to see whether `Spawn` gives us `-1`.

If you changed this to `!run_child("missing")`, you couldn't tell from the return value alone which step went wrong. Did we fail to create a process at all, or did the process we created return the wrong exit code? Creation is exactly the step we want to check, so we'll look directly at the return value of `Spawn`. Only when that last check passes too will you see the parent print `directory ok`.

## Make the test distinguish the two page counts

Open `test/boot.cmake`. Scroll down to this line and keep it and everything before it:

```cmake
    "test: both children exited"
```

Start at the next line, which lists the program names, and replace everything through the closing parenthesis of `set(expected`:

```cmake
    "busy hello ls mark mem parent ps test worker"
    "pid state name"
    "1 waiting parent"
    "running ps"
    "free pages:"
    "directory ok"
    "all processes reaped, free pages: 256")
```

We only require one `free pages:` along the way, but doesn't the output before shutdown contain the very same text? If we removed the print from `Mem`, could the last line pass the test for it? Scroll down to the loop that checks the output:

```cmake
foreach(event IN LISTS expected)
```

Every time we find a string we're looking for, the script drops everything it's read so far and looks for the next one in what follows. If we don't come across `free pages:` until the shutdown message, we won't be able to find `directory ok` after it.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
tail -n 7 build-10/kernel.elf.serial.log
```

I tried this with Clang and LLD 23.1.7. All five host tests and both boot tests passed. The final summary may look slightly different with a different version of CTest. Check that all seven passed, then read the serial log from the regular kernel:

```text
busy hello ls mark mem parent ps test worker
pid state name
1 waiting parent
8 running ps
free pages: 236
directory ok
all processes reaped, free pages: 256
```

If you see `running ps` but not the page count in the middle, go back up to the output of `ls` and make sure `mem` is there, then look for the corresponding `case Call::kMem`. What if you do get the intermediate page count but see this error afterwards?

```text
panic: initial process failed
```

Check that you wrote zero back to `args.first` and that you didn't reverse the condition on the final `Spawn`.

## How we used twenty pages

When we read `running ps` a moment ago, the other process in the table was `parent`, waiting for its child to exit. But the parent already had the exit code of `ps` before starting `mem`. So by the time `available()` actually runs, the `ps` that occupied a slot earlier has given back its pages. The two address spaces we need to count now are those of `parent` and `mem`.

Read the ELF program headers for the two programs separately in the terminal. Don't reach for `ls -l` to get the total file size just yet. When we loaded a program at Station 5, we only allocated pages for the loadable segments. The file header and the gaps between segments didn't necessarily get loaded along with them. <RefLink :id="2" preview="An ELF PT_LOAD entry uses p_memsz to describe the memory required once loaded." />

```bash
llvm-readelf -lW build-10/kernel-programs/parent.elf
llvm-readelf -lW build-10/kernel-programs/mem.elf
```

I've put the `LOAD` lines from the two outputs together in the order we ran the commands. Focus on the `VirtAddr` and `MemSiz` columns.

```text
Type   Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align
LOAD   0x001000 0x0000000000010000 0x0000000000010000 0x000265 0x000265 R E 0x1000
LOAD   0x001000 0x0000000000010000 0x0000000000010000 0x00005c 0x00005c R E 0x1000
```

Both programs have just one segment to load, and both start at `0x10000`. Now look at `MemSiz`. `parent` uses `0x265` bytes, while `mem` uses only `0x5c` bytes. Neither segment exceeds the page size of `0x1000`.

Open `kernel/process/load.cpp`. Can we have `map_segment` request just 92 bytes? We have to allocate whole pages, so even at only 92 bytes, `mem` still takes a page. Add that one program page to the four pages `map_stack` requests for the user stack and we're up to five pages per process.

That only gets us to ten pages, though. It's easy to write a virtual address on paper, but to get from `0x10000` to the page holding the instructions, the CPU has to follow the page tables we built. The page tables themselves come from this pool too. Open `kernel/memory/space.cpp` and see how many pages `Space::create` takes at the start. When we get to `Space::walk`, we'll count how many more it requests.

At the start of `create`, we request one page for the root page table and another called `supervisor`, where we set up the mappings the kernel uses. The kernel code and data mapped here are already in memory. We don't need to copy the kernel again, but those two tables really do take a page each.

When we map `0x10000` for the user program, we take a different entry in the root page table. Neither of the two levels of page tables beneath that entry exists yet, so `walk` has to request a page for the middle level and another for the lowest level. We've now taken four pages from the pool just for page tables.

When we come to map the user stack, `kUserTop` is `0x800000` and the four pages below it start at `0x7fc000`. The program and stack are both still in the first 1 GiB of low addresses, so we can reuse the middle table we just allocated for the user. But one lowest-level table covers only 512 pages of 4096 bytes each. That comes to just 2 MiB. `0x10000` lies in the first 2 MiB, while the stack is between 6 MiB and 8 MiB. We need to attach another table under a different entry in the middle table. That's the fifth page.

Add it up again now. Each process uses five pages for the program and stack and another five for page tables. Two processes use ten pages apiece, and `256 - 10 - 10` is exactly the 236 we read. As for the nine ELF files the directory borrows, we packaged them with the kernel. We didn't call `Pages::take()` in `mount` to get space for another copy of each one.

::: warning
Don't put a requirement in the test that there must be 236 pages left partway through. If the parent's program segment grows beyond one page someday, or another loadable segment appears, we'll need to redo the arithmetic using the new program headers. The final 256, though, is the number of pages we require everyone to give back. If you see `panic: leaked frames`, don't lower the number in the test. Go back and check `space.reset()` at exit and how we reclaim the page tables.
:::

## Try asking directly without starting a new program

I'd like you to measure those ten pages we just calculated on their own too. Make a copy in the experiment directory. If you've used the directory name below before, please pick an unused one.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/mem-parent && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/mem-parent/
cd ~/cppos-lab/lab/mem-parent
pwd
```

In the copy, find the `if` that ran `ls` a moment ago and insert these lines before it. Then scroll down to the `Print` that prints `directory ok` and put the same code before that too. Leave the `run_child("mem")` in between alone. We'll keep it for comparison.

```cpp
    if (Mem() != 0) {
        return 1;
    }
```

```bash
cd ~/cppos-lab/lab/mem-parent
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
grep -a 'free pages:' build-10/kernel.elf.serial.log
```

Here's what I read with the regular kernel:

```text
free pages: 246
free pages: 236
free pages: 246
all processes reaped, free pages: 256
```

Now there's no guessing whether `mem` takes up pages. When the parent calls `Mem()` directly, all we do is enter the kernel once from user mode. There's no new process to take any free pages. Start an extra child in the middle and the free page count drops from 246 to 236. Once the child exits, the parent tries the nonexistent `missing` again. Look at the next time it comes back and asks directly. Those ten pages are already back. Only after the parent exits too does the kernel read the final 256.

Type `cd ~/cppos-lab/mine` to return to your own project. Now you can find a program called `hello` in the directory. But if you wanted to save the `236` we just read in a file called `result`, we don't even have a place to keep the file's contents. We'll tackle that at [the next station, where we read and write our own files](../ch11-files/index.md), and while we're at it we'll try calling a file `hello` and see what happens.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="procps-ng" title="free(1) — display amount of free and used memory in the system" url="https://man7.org/linux/man-pages/man1/free.1.html" />
<ReferenceItem :id="2" author="System V ABI" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/elf/07-pheader.html" />
</ReferenceCard>
