---
title: "Building an Operating System"
description: "Write a small RISC-V kernel called cppos in C++ under WSL, or follow Cinux-Book from the boot sector to a working x86-64 operating system."
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
translation:
  source: documents/vol8-domains/operating-system/index.md
  source_hash: 5dd21b88333058b1131bc043581c25ce5f217cebf121ba0f8c4093fa32cd00c6
  translated_at: '2026-12-29T06:13:18+00:00'
  engine: anthropic
  token_count: 2299
---

# Let's Build a Tiny Operating System

If you're just getting started with WSL, start with [cppos: A Tiny Operating System in C++](./cppos/index.md). The [first time we boot our C++ kernel](./cppos/ch01-boot/01-first-boot.md), we'll have it print one line. Then we'll replace the shutdown request with `return` and see what changes in the terminal.

If you want to write an OS that can run a graphical desktop on an x86-64 computer, let's take a look at our companion project Cinux-Book.

## What this is about

The systems programming subdomain in this volume covers how application code calls the operating system's interfaces. There we went through POSIX on the Linux side and Win32 on the Windows side, on topics like files, processes, memory mapping, and terminals. POSIX is a set of standard interfaces shared by Linux, macOS, and BSD; Win32 is Windows' own.

This time we'll look at the other end of those interfaces and see how the OS itself takes shape, starting with the very first line of boot code. If you're building Cinux, you'll find the walkthrough and the matching code for each station in Cinux-Book.

## What Cinux is

Cinux is an x86-64 operating system hand-built from scratch, and also a Chinese tutorial written as it goes, in C++23. It starts with the first line of boot code in real mode. The MBR is the first sector the machine reads at boot, 512 bytes in all. Real mode, protected mode, and long mode correspond to the CPU's 16-bit, 32-bit, and 64-bit modes of operation; we switch through them in that order along with Cinux.

After that come physical memory, processes and scheduling, and system calls, then the ext2 filesystem, multicore, USB, NICs, and TCP/IP, and finally a graphical desktop. ext2 is a Linux filesystem. At the last station you can use Cinux's own GCC, the compiler for C and C++, inside the graphical desktop to rebuild the kernel.

Code and text move forward together. Each station corresponds to a tag: a tag is a label the repository puts on one commit, and you can check out that tag — checking out means switching the repository to the code at that label. The text only explains why things are the way they are; the rest is left for you to type into QEMU yourself. QEMU is software that emulates an x86 machine on your computer, and Cinux runs inside it.

## How the two repositories divide the work

Follow along with the [Cinux-Book repository](https://github.com/Awesome-Embedded-Learning-Studio/Cinux-Book), where code and text sit together; it has its own [Cinux-Book site](https://awesome-embedded-learning-studio.github.io/Cinux-Book/). The [Cinux repository](https://github.com/Awesome-Embedded-Learning-Studio/Cinux) is the one that explores ahead — if you want the newest kernel code, go there. The [learning roadmap page](https://github.com/Awesome-Embedded-Learning-Studio/Awesome-Embedded/blob/main/document/roadmap/index.md) of our studio's central Awesome-Embedded repository makes the same split: Cinux keeps exploring frontier system capabilities, and Cinux-Book picks out the capabilities that have stabilized and replays them for teaching. Both repositories are MIT licensed.

## How far it has got

As of 2026-12-04, the README's current status says the mainline has reached `r35_gui_fin`, the graphical desktop and self-rebuild, while the text has serialized up to the network stack and NIC driver. On the site, every station page from 00 Armory to 35 Desktop Lights Up — 36 stations in all — opens; we visited and checked each one while writing this page. The journey home page says the old version is being rewritten.

Their side calls one station a volume, and the volume name is the station name. From 27 Driver Framework onward, the station titles still carry the label "volume name draft". On the site progress table, 00 Armory through 07 Kernel Takeover are marked done, and the other 28 stations are marked open. We couldn't find any explanation of what standard done and open are filled in by, so they're written here as they stand; don't read them as "finished" or "not started yet". When you read, go by the latest text on the site.

## What you can do once you're in

Once the system is up, here are a few things you can do inside it; the README's "at a glance" section has screenshots.

- Open a terminal and run `ping baidu.com`; the replies really make the round trip out to the internet and back.
- Use `ps` to look at the process table, `ls /` to look at the ext2 directories, and `mount` to see the mount relationships.
- `~/Cinux` holds the entire source; run `cmake --build build -j` there and you can rebuild the kernel from inside the system.

## What background you need

Their only assumption about the reader is this: you've written code in some language. If you're not comfortable with C, haven't touched assembly, or are new to the command line, don't worry. They've prepared a [primer volume](https://awesome-embedded-learning-studio.github.io/Cinux-Book/primer/), going from bringing Linux into Windows all the way to inline assembly, to fill these gaps one by one.

## Articles on this site you can read alongside

Readers coming from our side usually already have the language down; what needs filling in is often the machine end, so the articles below are optional reading. Come back to them when you reach the matching station and want background.

- [A walk through multi-level page tables: translating virtual addresses to physical addresses](../../vol10-open-lecture-notes/cpu-book/06-page-table-walk/), corresponding to 05 Long Mode — laying identity maps in the three tables starting at 0x1000 so that virtual and physical addresses correspond one to one — and also to 19 Lazy to the Bone, which covers going from the registry to demand paging; the registry is the table their side maintains for virtual memory areas.
- [Function calls and returns: stack frames, call, and ret](../../vol10-open-lecture-notes/cpu-book/02-function-calls-and-stack-frames/), corresponding to 12 Taking Turns at the Helm, which covers voluntary and preempted context switches, and also to 22 One Body, with one stack per thread.
- [Program startup: from exec to main](../../compilation/14-program-startup.md) and [Object file anatomy: what's inside a .o](../../compilation/04-object-file-anatomy.md), corresponding to 17 Birth and Reaping, where the kernel learns to fork a child process, load and run an ELF executable with execve — ELF is the executable format on Linux. They also correspond to 25 Handing the Second Half to the Interpreter, which covers ELF dynamic linking, and 34 Compiling Itself.
- [Systems programming overview: user mode, kernel, and the map of the two camps](../systems-programming/00-overview.md), corresponding to 13 Downstairs Opens for Business, which covers ring 3 and syscalls. Ring 3 is the privilege level where user mode lives — the permission tier the CPU assigns to ordinary programs — and a syscall is the entry point through which a program asks the kernel to do something.
- [Who interrupts whom: how NVIC preemption priorities are ordered](../embedded/f103/04-time/04-nvic-preempt-priorities.md), corresponding to 08 It Hurts and 09 It Listens, set against Cinux's own exception and interrupt tables on x86-64. NVIC is Cortex-M's interrupt controller, handling the queuing and release of interrupts.
- [Volume 5: Concurrency](../../vol5-concurrency/), corresponding to 12 Taking Turns at the Helm, covering spinlocks, yielding, and waking, and to 26 Bringing the Second Brain Online, covering APIC and shared scheduling. APIC is the x86 controller for interrupts between cores.

## How to run it

Open a terminal in the directory where you want to put the repository and type the following four commands in order. They assume QEMU and the other packages are already installed; the note below says where to find installation instructions. The `git clone` here takes `--recursive`, which pulls in submodules too. CMake is the build tool: `cmake -B build -S .` configures the project into the `build` directory. The final `run_gui` is a build target that compiles Cinux and then starts the desktop version in QEMU.

```bash
git clone --recursive https://github.com/Awesome-Embedded-Learning-Studio/Cinux-Book.git
cd Cinux-Book
cmake -B build -S .
cmake --build build --target run_gui -j
```

When the four commands finish, you're in the `Cinux-Book` directory, and the later commands all run from there. Whether it worked is visible in the QEMU window: what lights up in there is Cinux; after the boot log scrolls by, it goes straight into the Vesper desktop. If you only want the command line, replace `run_gui` with `run`. For a kernel with debug symbols, use `run_debug`.

::: warning The first build needs network access, and packages have to be installed for your distribution
The first build downloads a fixed version of Buildroot over the network; Buildroot is a set of tools for building embedded Linux systems. It builds a 1.5 GiB development disk, which depending on your connection speed may take a while; after that, everything is reused from the local cache. Running the full system requires a string of packages such as QEMU. The install commands for Ubuntu, Debian, and Arch are in the README's ["Getting Your Machine Ready"](https://github.com/Awesome-Embedded-Learning-Studio/Cinux-Book#装备你的机器) section; pick the one for your distribution.
:::

The README lists minimum requirements of GCC 14 or newer plus CMake 3.16 or newer. This is enough for host tests: without starting QEMU, the tests run directly on your computer. The command is:

```bash
cmake --build build --target test_host -j$(nproc)
```

## The follow-along route

Start at the [journey home page](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/) — each station has its own tag, and you just check out the tags in order. We grouped the 36 stations into nine stretches by content; each stretch says only what it does, and its link lands on the stretch's first station.

- [00 Armory](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/00-armory/) through 03 VESA Display Setup: the result types, formatting engine, assertions, and test framework you have in hand before touching the kernel, then from the 512-byte boot sector to the first bit of C++ code, then to the second-stage boot code stage2's own stack and a memory map, and finally asking the graphics card for a canvas.
- [04 Protected Mode](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/04-pm/) through 07 Kernel Takeover: switch from 16-bit real mode into 32-bit protected mode, bridge from 32-bit into 64-bit long mode, bring the first kernel in from disk, then get it to speak on its own serial port and record memory in its own bitmap of one bit per page. A bitmap and stage2's memory map are two different things.
- [08 It Hurts](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/08-pain/) through 10 Its Own Face, Its Own Ears: stand up its own exception and interrupt tables, self-test at boot in QEMU, then hook up the screen and keyboard so that typed characters appear on the display.
- [11 Memory Takes Charge](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/11-reign/) through 13 Downstairs Opens for Business: the kernel takes over the page tables, learns task switching and timer-driven scheduling, then puts execution into ring 3 and sets up the service counter for system calls.
- [14 Starting Without a Disk](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/14-storage/) through 17 Birth and Reaping: while the machine still has no disk, files and names live in the kernel's heap; then it learns to recognize the disk, read and write ext2, and finally forks child processes, swaps programs with execve, and waits for the child to exit.
- [18 Interlude](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/18-interlude/) through 25 Handing the Second Half to the Interpreter: the interlude writes no code; it explains why the author tore down and rewrote the kernel back then. Then come signals and threads, then musl (a C standard library) and busybox (command-line tools) are brought aboard, along with the /dev and /proc they need, and the road reaches ELF dynamic linking.
- [26 Bringing the Second Brain Online](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/26-smp/) through 28 Security: bring the second CPU core online, gather the devices that until then had been hooked up individually into a unified driver framework, then turn on NX, SMEP, and SMAP — three CPU protection switches — so that a pointer handed up from user mode is no longer taken at its word.
- [29 Checksums and the Loopback Stack](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/29-netstack/) through 32 TCP Complete: set up a test bench on the development machine, stand up and verify the protocol stack's pure logic layer on it — this step doesn't touch the kernel. Then light up the NIC and send the first ping, and add UDP, sockets, and TCP.
- [33 Swapping the Blood on Disk](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/33-ecosystem/) through 35 Desktop Lights Up: unify the on-disk C library on glibc (GNU's C standard library), make init the first process after boot, bring the whole GCC family into the system, build a new kernel inside it, and finally light up the desktop.

## Related content

- [Systems Programming](../systems-programming/) sits at the other end of the interface and covers how application code calls the operating system. Come here after reading that side, and you'll see who inside the kernel handles the interfaces you call.
- [A Reader's Guide to visor](../gui-graphics/visor/) introduces a walkthrough that builds a GUI framework from scratch. Cinux is one of its hosts. As of 2026-12-04, visor can convert frame formats and input events. Work on the kernel adapter is a separate effort in the Cinux repository.
- [Building ZerOS](../embedded/zeros/) covers a real-time operating system (RTOS) for Cortex-M microcontrollers. Read the two side by side to see how the architectures differ in their handling of interrupts and scheduling.
