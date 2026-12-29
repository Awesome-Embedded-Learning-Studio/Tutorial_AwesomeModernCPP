---
title: "Booting Our C++ Kernel for the First Time"
description: "We build cppos on Linux, boot a RISC-V virtual machine in QEMU, then replace shutdown with a function return to see what changes on the serial port and at the command line."
chapter: 1
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch01-boot/01-first-boot.md
  source_hash: 35dd53b01d7d4d5cc8b1748e51a515dacf360d6aca5f7e720b25ffb5645bcb25
  translated_at: '2026-12-29T06:11:49+00:00'
  engine: anthropic
  token_count: 3089
---

# Booting Our C++ Kernel for the First Time

In the [previous article](./00-what-is-os.md) we saw that `main` returns 0 to the operating system, which reads our commands, finds programs, and manages memory for us. Today we'll see what that thing on the receiving end of the 0 looks like.

Take a look at the C++23 code we're going to run today. We've pulled a few lines out of `boot/kernel.cpp` in the reference project. No need to type them in.

```cpp
extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    Shutdown();
}
```

Even if you've never seen `extern "C"` before, you can still read the function body just fine. (It's simple enough. We're telling the compiler, “Hey, the symbol you export is called `KernelMain`. Spare us your fancy little name-mangling tricks!”)

We print a line with `Print` and then, of all things, call `Shutdown` to request a shutdown. Once we're done printing, can't we just return from the function? Why write a whole separate function to shut down?

Let's try it in a Linux terminal using this ready-made project. Once you've got it running, replace `Shutdown();` with `return;` yourself. We'll rebuild and run it again. Both times, once you see the line of text, take one more look at where the cursor ends up.

## Which Computer We're Shutting Down

When you open a terminal, you already have a Linux system running. When you type a command and press Enter, who reads what you typed and finds the program to run? The program that does that job is a command interpreter. Ours is called Bash. When the program finishes, you'll see the Bash prompt. It usually ends in `$` to tell you it's ready for another command.

An ordinary C++ program we write on Linux also has some supporting code that calls `main` when it runs. Under C++23, writing `return 0;` in a `main` like this has the same effect as leaving the function normally and then calling `std::exit(0)` to terminate the program. Once the program has finished, we can check its exit status in Bash. The 0 we wrote means success. <RefLink :id="1" preview="What happens when main returns in an ordinary C++ program." />

What if we're writing the operating system ourselves? Surely we don't have to replace the Linux installation we're using just to try out our code. We'll run a program called QEMU on Linux and have it emulate a computer with a processor and memory. We can even attach all sorts of peripherals to it. We call the computer we emulate this way a virtual machine.

The processor we've picked for the virtual machine uses the RISC-V instruction set. To know which instructions a processor can execute and how to represent them, we look at its instruction set. You'll see `riscv64` later. The 64 means we've chosen a 64-bit RISC-V processor. It doesn't matter if the computer on your desk has a different processor. QEMU will handle executing these instructions.

We call the part of the OS that manages resources like the processor and memory the kernel. What kernel shall we install on our virtual machine? We'll use cppos, where the code above comes from. Our kernel is still tiny. It can't even run an ordinary C++ application yet. Getting it to print a line will be quite an achievement.

So we're running QEMU on Linux, and cppos runs on the computer that QEMU emulates. It's the virtual machine that `Shutdown()` will shut down. Once QEMU exits, you're still in the same terminal.

## Before We Start

All right, time for a roll call of the tools! Got your terminals ready, everyone?

```bash
clang++ --version
ld.lld --version # https://lld.llvm.org/ Ha!
llvm-objdump --version
cmake --version
ninja --version # Well, Makefiles are fine too if you prefer. Here cmake --build build -j will call Ninja.
qemu-system-riscv64 --version
```

If you see `command not found`, Bash couldn't find the program you asked it to run. Check the spelling of the command (especially the two plus signs at the end of `clang++`), then go back to the list of tools on the home page and see which one you're missing.

## Keeping a Separate Copy of the Reference Project

Let's give our project a permanent home. `~` stands for the current user's home directory, and `/` separates successive directory names. Below, we use `mkdir` to create a directory called `cppos-lab` in our home directory, `cd` to switch to the directory we just created, and `pwd` to check where we're standing now.

```bash
mkdir ~/cppos-lab
cd ~/cppos-lab
pwd
```

The path you see should end in `/cppos-lab`. If `mkdir` reports `File exists`, there's already a directory with that name. Once you're in it, type `ls` to see what's there. We'll use `source` to hold the code we download and a separate `reference` directory for the copy we'll edit. If you've done this experiment before, don't copy the project into an existing directory a second time.

If you already have the full tutorial repository, skip the next few commands for downloading the code. The repository contains other volumes too. We only want the code for this chapter, so there's no need to download the entire tutorial along with its full revision history.

```bash
cd ~/cppos-lab
git clone --depth 1 --filter=blob:none --sparse https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP.git source
cd ~/cppos-lab/source
git sparse-checkout set code/volumn_codes/vol8-labs/cppos/ch01-boot
```

We use `git clone` to fetch the repository into `source`. `--depth 1` tells Git to fetch just the most recent commit in the history, and `--filter=blob:none` lets Git download file contents on demand. Because we added `--sparse`, all we can see at first are the files at the top level of the repository. Only on the last line do we tell Git which directory of code we want to check out.

If you're using an existing full repository, go to the repository root, the directory where `ls` shows both `code` and `documents`. If you just downloaded the code with the commands above, you're already there. We'll use `cp` to copy the project, with `-r` to include the contents of all its subdirectories.

```bash
cp -r code/volumn_codes/vol8-labs/cppos/ch01-boot ~/cppos-lab/reference
cd ~/cppos-lab/reference
ls CMakeLists.txt boot/kernel.cpp
```

Once `ls` lists two files, we can start working in `reference`. Even if we make a mess of the code later, the original is still in the repository. If you see `No such file or directory`, check the output of `git sparse-checkout set` for errors. Another possibility is that `reference` already existed before you copied the project. Type `ls` and see whether there's an extra `ch01-boot` directory nested inside it.

## How to Run It Once We've Built It

Run the following commands in `reference`. If you've just closed your terminal (oh, don't do that, keep one open!), reopen it and pick up at `cd`.

```bash
cd ~/cppos-lab/reference
cmake -S . -B build -G Ninja
cmake --build build
ls build/kernel.elf
```

> Not too familiar with CMake? Well, take a look at the engineering material in Chapter 7 `=-=`.

Let's go over what those two lines do. At the project root there's a file called `CMakeLists.txt`. It lists the source files in the project and the compiler flags to enable. The first `cmake` command configures the project. `-S .` says the source is in the current directory, `-B build` puts the generated build files in `build`, and `-G Ninja` chooses Ninja as the tool that will actually run the compilation commands. Once configuration is done, `build` contains a set of instructions Ninja can read. It's the second command, `cmake --build build`, that actually compiles and links. For today it's enough to remember which line does what. Chapter 7 explains why CMake separates configuration from building.

Once compilation and linking are complete, `ls` will list `build/kernel.elf`. Heh, there's the kernel QEMU wants! We've saved the kernel in an ELF file. Along with the instructions the processor can execute, it records where to put the contents in memory and the address where execution starts.

When we compile a Linux program, we can often run it just by putting `./` in front of the file name. Don't type `./build/kernel.elf` this time. We've built a RISC-V kernel for the virtual machine to boot, and we can't run it as an ordinary Linux program. The reference project has a build target called `run` ready for us. Run that target to start QEMU with the kernel we just built.

```bash
cmake --build build --target run
```

Don't wait for another window to pop up. Our emulated computer has a serial port through which a program can send data one character at a time. The project tells QEMU to connect that port to the terminal we're using, so you'll see a long stretch of text scroll past. (Much of the stuff at the top comes from OpenSBI. Never mind that for now, it's not ours.) Look for the following output. Just look, don't type it.

```text
cppos: supervisor online
```

This time the Bash prompt should appear immediately afterward. That's the very line printed by the `Print` we saw at the start, with the `\n` at the end moving the cursor to the next line. But now we have a question. Our function printed just one line. Who wrote all that text above it?

## Scrolling Back Through the Serial Output

Scroll up in the terminal and find the name OpenSBI spelled out in giant letters. Here's a line we saw above it on this run. Your version number may differ.

```text
OpenSBI v1.8.1
```

The QEMU machine model we've chosen is called `virt`. Boot this model with its default settings and QEMU loads a piece of firmware called OpenSBI. By firmware here we mean a program that prepares the kernel's execution environment at boot. Before our kernel has even started executing, OpenSBI is already running in the virtual machine and has even printed the devices it recognized to the serial port. <RefLink :id="2" preview="How QEMU's RISC-V virt machine loads the default firmware and kernel." />

Follow the lines starting with `Platform` down to the console responsible for displaying text. Here's the line we got.

```text
Platform Console Device     : uart8250
```

`uart8250` is the serial device we're using. Seeing OpenSBI's output tells us there's a working path from the virtual machine's serial port to our terminal. But even a screenful of device information doesn't show that our own C++ code has run yet. Look farther down for `Next Address`. We've pulled out a few adjacent lines.

```text
Domain0 Next Address        : 0x0000000080200000
Domain0 Next Arg1           : 0x0000000087e00000
Domain0 Next Mode           : S-mode
```

Read the first and third lines. `Next Address` is the address where OpenSBI is about to tell the processor to continue execution. Drop the leading zeros and it's `0x80200000`. The `0x` means the digits that follow are in hexadecimal. We'll meet this address again when we decide where to put our kernel in memory ourselves. What about the `S-mode` in `Next Mode`?

When you write an ordinary application, can you let it change the memory the OS is using at will? If you could, one bad pointer in our code could take other programs down with it. RISC-V processors have different privilege levels to restrict what the code currently executing can do.

Our ordinary applications generally run in User mode (U-mode). The OS kernel needs to manage other programs, so we'll run it at a higher privilege level, Supervisor mode (S-mode). Above that there's Machine mode (M-mode). On this machine, that's where OpenSBI runs. <RefLink :id="3" preview="RISC-V privilege levels and the SBI used by programs in Supervisor mode." />

Look at `Next Mode` again. OpenSBI is preparing to run the kernel that comes next in Supervisor mode. That's where the `supervisor` in `supervisor online` comes from. Changing the string to something else won't change the processor's privilege level, mind you. What the printed text tells us for sure is that our kernel has made it to `Print`.

Is OpenSBI still useful once it's handed the processor over to us? Yes. SBI stands for Supervisor Binary Interface. It specifies how a program in Supervisor mode requests services from the execution environment underneath it. Our kernel doesn't know how to drive the serial port itself yet. `Print` uses an SBI service to ask OpenSBI to send our characters for us. Even the `Shutdown` we saw at the start uses the same interface.

## Replacing Shutdown with a Return

We want to find out what happens without the shutdown request, so let's change just the `Shutdown();` below `Print`. Before we start, back up the original file as `boot/kernel.cpp.bak` so we can restore it afterward.

```bash
cd ~/cppos-lab/reference
cp -i boot/kernel.cpp boot/kernel.cpp.bak
```

The `-i` tells `cp` to ask before overwriting an existing file. If you stopped halfway through last time and already have a backup, answer `n` to keep the original backup. Open `boot/kernel.cpp` in your favorite editor. You should recognize the code from the start of the article. This is our first file edit. In later articles we'll just tell you which file to open. Save and exit as you normally do in your editor. If you get a blank page, don't type into it yet. Close it and check the directory and file name you typed.

Use the arrow keys to move the cursor to the end of the `Shutdown();` line, backspace over the entire function call, and replace it with `return;`. The return type of `KernelMain` is `void`, so we don't write `return 0;` here. We've shown only the edited function below for you to check against. Leave the `#include` lines at the top of the file alone. Don't replace the whole file.

```cpp
extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    return;
}
```

Save the changes and go back to the command line. The editor changed only the source file. To get the virtual machine to run the `return;` we just wrote, we have to recompile. A heads-up: this time, if you do nothing, QEMU will look as if it's stuck in your terminal. You'll need Ctrl + C to get out!

```bash
cmake --build build --target run
```

If you'd rather not press Ctrl + C, let `timeout` give QEMU five seconds. If you see the cursor sitting just below the printed line, wait out the five seconds. No need to reboot your computer.

```bash
echo $?
```

`echo` displays what follows it. Here `$?` is the exit status Bash saved for the previous command. We're checking the exit status of `timeout`, which has no direct connection to `KernelMain` inside the virtual machine. With the command we just used, 124 means that after the full five seconds QEMU still hadn't exited on its own, so `timeout` terminated it. <RefLink :id="4" preview="Time limits and exit statuses in GNU timeout." /> Type `echo $?` again and this time you'll be reading the exit status of the previous `echo`.

So we need to look at the text on the screen and the exit status together. A 124 alone can't tell us where those five seconds went. If even `cppos: supervisor online` didn't appear, we can't say that the kernel made it as far as printing. But if all we showed you was `cppos: supervisor online`, could you tell which version of the kernel we'd just run?

## Putting the Shutdown Request Back

When the prompt returns, copy the backup back into place. This time `cp` will overwrite `boot/kernel.cpp` with the original we saved. If you've made other changes you want to keep, remember to save a separate copy of the edited file. Then we'll build as usual and boot once more using the project's `run` target.

```bash
cd ~/cppos-lab/reference
cp boot/kernel.cpp.bak boot/kernel.cpp
cmake --build build
cmake --build build --target run
```

You should see the prompt again shortly after the line of text. If you suspect those extra seconds had something to do with changing the startup command, run the entire `timeout 5s` line above again in this directory and check its exit status immediately afterward with `echo $?`. This time QEMU exits on its own. We don't have to wait the full five seconds, and we get 0 on a normal exit.

Half our opening question is still unanswered. Normally when we return from `main`, the code that called it takes over and terminates the program for us. So who calls `KernelMain` in the virtual machine? Once that function has returned, what does the processor execute next, and why doesn't QEMU exit? When we get to [how the kernel requests shutdown](./05-shutdown.md), we'll look back at what the processor was doing during those five seconds.

Keep your working copy of `reference`. In the next article we'll [start in an empty directory and compile C++ code for RISC-V](./02-cross-compile.md), doing by hand the first step we just left to CMake and Ninja.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="Main function" url="https://en.cppreference.com/cpp/language/main_function" />
<ReferenceItem :id="2" author="QEMU" title="RISC-V System emulator" url="https://www.qemu.org/docs/master/system/target-riscv.html" />
<ReferenceItem :id="3" author="RISC-V International" title="The RISC-V Instruction Set Manual, Volume II: Privileged Architecture, Introduction" url="https://docs.riscv.org/reference/isa/v20250508/priv/priv-intro.html" />
<ReferenceItem :id="4" author="GNU" title="timeout: Run a command with a time limit" url="https://www.gnu.org/software/coreutils/manual/html_node/timeout-invocation.html" />
</ReferenceCard>
