---
title: "What an Operating System Is and How Big Ours Will Be"
description: "Starting with who gets the 0 that main returns, we look at what the operating system manages for a program, take a quick trip through history, and see which pieces we'll build over the thirteen stations of cppos."
chapter: 1
order: 0
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch01-boot/00-what-is-os.md
  source_hash: 13be9d240be33ae4a42030732f35b69e457cd96e13525c39d629c59aba7e7383
  translated_at: '2026-12-29T06:11:49+00:00'
  engine: anthropic
  token_count: 1919
---

# What an Operating System Is and How Big Ours Will Be

Yes, yes, the Internet is full of blog posts about the history of operating systems and articles titled `WHAT IS AN OPERATING SYSTEM`. One place worth a look is `osdev`. We leaned on its references a lot when we were building our own system from scratch. Keep it handy: [OSDev](https://wiki.osdev.org/Expanded_Main_Page).

This time, though, we'd like to come at operating systems from a slightly different angle. Now, go back to Hello World in Volume 1... Oh, can't be bothered? Fine, we'll write it out!

```cpp
#include <iostream>

int main()
{
    std::println("Hello, world!");
    return 0;
}
```

How many of us have ever wondered about that `return 0`? Who gets to see the 0? The operating system quietly working away behind the scenes, that's who.

Operating system: “All these years working quietly in the background, and you've finally noticed me.”

Yep. Now we're going to take you apart.

We type `./demo` in a terminal to run our binary (assuming you've happily run `g++ -o demo demo.cpp` already. If that means nothing to you, head back to Volume 1). Out comes “Hello, world!” Quite a lot has to happen in between. Get comfortable. Here comes the sermon!

The operating system reads the characters you typed into the shell it provides, delivered by the keyboard driver. Ah, a dot, a slash, D, E, M, O. Off it runs to the right disk and hollers, “Hey, disk, find me that `demo` file under, uh, such-and-such a path!” The disk rattles away and hands it over. The OS tosses it straight into a process: “Go on, buddy, you and the CPU can duke it out.” Into memory it goes, the CPU chomps through the instructions and executes the code, and when it's all over, the process is gone and the OS very politely tells the shell to print a fresh line.

The middleman doing all that work is a program called the **operating system**. Linux, Windows, and macOS are all operating systems. They do these things for every program. We call the part of the OS that manages resources like the processor and memory the **kernel**. The shell you type commands into is an ordinary program too. It can't go poking at the disk and memory directly on its own. It has to ask the kernel for help. The entry point a program uses to ask the kernel for a service is called a **system call**. We'll write one ourselves later.

## What the Operating System Manages for Programs

Some of our friends who know computer architecture might hiss at this, but we're going to say it anyway. Think of a computer as a processor, a chunk of memory, and a few peripherals. Programs want to use them. There's only one of each, and a whole lot of programs.

A logical core of a processor can execute instructions from only one program at a time. You can have a browser and a music player open together because the OS lets them take turns on the processor. Each runs for a little while before the next takes over, so fast you don't notice.

For convenience, we'll call one run of a program a **process**. The OS has to remember how far each process has got and whose turn comes next.

As far as the OS is concerned, there's just one chunk of memory too. Each program thinks it has a huge range of addresses starting at 0 all to itself. In reality, the OS, with help from the processor, translates each process's addresses to different corners of physical memory. We call this layer of translation a **page table**. We'll fill one in ourselves later. It's also spectacularly easy to mess up.

It's even more obvious with peripherals. There's one screen and one keyboard, and only the OS knows where files live on the disk. A program that wants to read a file has a name to go on. The OS finds the file on disk for it. That's the **file system**.

So the OS manages four things: processes, memory, files, and system calls. Type `cat note | grep hello` in a terminal and the OS does all four at once. It starts two processes, gives each its own memory, opens the file `note` for `cat`, and lets the two processes pass data through the pipe in the middle using system calls.

## So Where Did All This Come From

Operating systems didn't always look like this. Whenever we talk about operating systems in a teaching project, we have to spend a little time on their history. We've been there ourselves, going around in circles trying to understand concepts because we didn't know the history behind them. We'd hate to see beginners get just as tangled up. Operating systems are fun!

The earliest computers ran one program at a time. An operator fed in a stack of cards, waited for the program to finish, then put in the next stack. By the 1960s, machines were so expensive that it seemed a terrible waste to leave programs waiting in line. People wanted several programs in memory at once, so that while one waited for input, another could use the processor. That's **multiprogramming**. Concepts like processes and scheduling date from that era.

In the summer of 1969, Ken Thompson at Bell Labs wrote a small system on an idle PDP-7. Dennis Ritchie soon joined him. Their system was much smaller than the enormous systems of the day. In 1973 they rewrote it in the newly invented C language, so moving to a different machine took just a recompile. That was Unix. Trace the ancestry of Linux and macOS on your computer or Android and iOS on your phone and you'll find your way back to it. We can safely call Unix the granddaddy of them all. <RefLink :id="1" preview="Salus describes Thompson writing the Unix prototype on a PDP-7 in the summer of 1969." /><RefLink :id="2" preview="Ritchie and Thompson's brief history: rewriting the system in C in 1973 and keeping it small and simple." />

In 1991, Linus Torvalds, a student at the University of Helsinki, took inspiration from a small teaching system called Minix and wrote his own Unix-like kernel that ran on a 386 PC. In August he posted to a newsgroup saying it was just a hobby. By October he'd released the source. Put that kernel together with the compiler, shell, and other tools the GNU project already had ready, and you get today's Linux. <RefLink :id="3" preview="Torvalds's original October 1991 post announcing the Linux kernel on comp.os.minix." />

Of course, all these operating systems run on x86. All the OSes out there run on x86. Hey, not ours! We're running on a RISC-V CPU.

> We talked this over with folks in the group chat, and, well, it's simple. There's so much history hanging off x86 that we'd rather not spend the whole boot stage going on about features nobody uses anymore. The Intel architecture manual has been telling us for ages, for instance, that we go straight into shadow mode at boot. Who's got time for real mode? No need to explain thoroughly obsolete features...

RISC-V! (Not “Rick Five” `=-=`.) It was born in May 2010 at Berkeley's Parallel Computing Lab. Professor Krste Asanović and two graduate students, Yunsup Lee and Andrew Waterman, originally had a little three-month project in mind. It's an open-source instruction set. Anyone can build a processor to that specification, and that's just the sort of machine we'll emulate with QEMU. <RefLink :id="4" preview="RISC-V International's own account of the origins of RISC-V: May 2010, Berkeley Par Lab." />

There's another branch of the story even closer to home. Your router, fitness band, and the controllers in your car all run operating systems too. They're much smaller than Linux. Some don't even have a file system or a shell and just look after processes and memory. That's roughly the size of the cppos we'll write. Ours will have a shell and be able to read files, but we'll build just enough of each feature to get by.

## How Big Our cppos Will Be

That `cppos>` prompt you saw in the [project guide](../index.md) is what we're going to build. It runs on a RISC-V machine emulated by QEMU, with one processor core, 128 MiB of memory, and a serial port doing duty as screen and keyboard. After thirteen stations you'll have an operating system that does the following:

- At Station 1 we get the kernel running. We boot, set up the stack, zero memory, and call into C++, then use the firmware interface to print to the serial port and shut down.
- Stations 2 and 3 cover memory. We divide physical memory into pages to lend out and take back, then fill in a page table so each process sees its own addresses.
- Station 4 covers privilege levels. The processor has Supervisor and User modes. To ask the kernel for help, a user program has to trap into the kernel with `ecall`. That's the entry point for system calls.
- At Stations 5 through 8 we manage processes. We load an ELF file into memory to make a process, define system calls, let two processes take turns running, and have a parent process wait for a child to exit.
- Station 9 covers scheduling. We use timer interrupts to interrupt the running process so the kernel can switch to another at regular intervals.
- Stations 10 through 12 cover files. We build a little file system that lives entirely in memory, add reads and writes, and finally write a shell that reads your commands and starts programs by name.
- At Station 13 we isolate faults. If a process goes wrong, the kernel cleans it up and the other processes keep running as usual.

Think back to `./demo` at the start. In cppos the equivalent is typing `hello`. The shell passes the program name to the kernel, which finds the image in the file system, gives it some memory, loads it, and switches to User mode to run it. `hello` asks the kernel to print to the serial port. When it exits, the kernel notifies the shell, and the shell prints `cppos>` again. Follow a single command all the way from the application to the kernel, and you've written every line yourself.

There's plenty we won't do: multiple cores, networking, a graphical interface, or a real disk driver. We'll leave those to our sister project, Cinux-Book. That one starts with the very first sector an x86-64 PC boots from and goes all the way to a desktop. We want cppos small enough to follow a single command all the way through.

The [project guide](../index.md#动手之前要备好的工具) covers installing the tools. Once they're ready, let's [boot our first kernel](./01-first-boot.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="Peter H. Salus" title="A Quarter Century of UNIX" url="https://ia800304.us.archive.org/35/items/aquartercenturyofunixpeterh.salus_201910/A%20Quarter%20Century%20of%20UNIX%20-%20Peter%20H.%20Salus.pdf" />
  <ReferenceItem :id="2" author="Dennis M. Ritchie and Ken Thompson" title="The UNIX System: A Simplified History" url="https://people.computing.clemson.edu/~mark/322/Unix_Ritchie_and_Thompson.pdf" />
  <ReferenceItem :id="3" author="Linus Torvalds" title="Free minix-like kernel sources for 386-AT (comp.os.minix, 1991-10-05)" url="http://archive.kernel.org/oldlinux/download/linux-devel.pdf" />
  <ReferenceItem :id="4" author="RISC-V International" title="About RISC-V: History" url="https://riscv.org/about/" />
</ReferenceCard>
