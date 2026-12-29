---
title: "cppos: A Tiny Operating System in C++"
description: "Why can you type another command after Hello, C++! appears? Let's write a small operating system in C++ on a 64-bit RISC-V machine emulated by QEMU."
chapter: 0
order: 0
sidebar_order: 90
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
sidebar: false
aside: false
pageClass: cppos-landing
prev: false
next: false
translation:
  source: documents/vol8-domains/operating-system/cppos/index.md
  source_hash: cabd9fcf19f2fb9d9cce45a0d0771fbfc3c25fb3d068ae8d061ef7bd2d837e9e
  translated_at: '2026-12-29T06:05:05+00:00'
  engine: anthropic
  token_count: 2417
---

<CpposHome />

::: details Why I wanted to write a tiny operating system

> I picked the name on a whim, so don't read too much into it. It was Christmas 2026, OpenAI was resetting limits left and right, and I was looking for a fun project to wrap up the series. Nothing too hard, but something you couldn't finish in a single file, either. By then 6.3-Astra could just about manage a decent conventional project. So I thought, why not have it “distill” Cinux, a marathon of a project I'd worked on before? Let's make a really, really small OS, just big enough to use. That's how cppos started.
>
> Don't panic. Yes, AI wrote the first pass. Unfortunately, no matter how many constraints I gave it, the result was… well. I went through it by hand. Oh, finally, a project a human being could read. At least now if I hand it to you and you ask about a particular bit, I can say, “Oh, that bit!” and go on about it for a while.

The first seven volumes have given you quite a bit to work with. Maybe you're here because you're curious about operating systems. Or maybe you're wondering, “How on earth did I end up here?” Either way, pull up a chair and open a terminal. If you've hung on to an IDE in the age of LLMs, or still use a text editor like VS Code as I do, open that too.

Before diving in, take a look at [Station 0](./ch00-prerequisites/index.md). It introduces the RISC-V instruction set, registers, privilege levels, and traps we'll use over the next thirteen stations. If you've written RISC-V assembly before, feel free to skip it and come back when you run into an unfamiliar instruction or register.

:::

## Tools to have ready {#动手之前要备好的工具}

::: details Running in the browser vs. running on your computer

Click Start, wait for `cppos>` in the terminal, type `hello`, and press Enter. See `hello from user`? Try `ls` to see what else we've written for this little system. When you're done, type `exit` to shut down.

Station 13 runs by default. You can choose an earlier kernel from the drop-down, too. The first 11 stations shut down when their programs finish. We don't write a shell that takes commands until Station 12. Switching stations reboots the system, so any files you wrote inside it disappear.

The browser uses [micro-forge](https://github.com/Awesome-Embedded-Learning-Studio/micro-forge) to emulate a RISC-V processor. It starts right at the kernel entry point, so you won't see the screens of OpenSBI output that QEMU prints below. To edit and recompile the code, you'll need the following tools on your own computer.

:::

These are the package names on Arch Linux. On other distributions, check your package manager for the equivalents.

| Tool | Arch package | What we use it for |
| -------------------------------------------------------------- | -------------------------------------------------- | --------------------------------------------------------------------------------- |
| Clang (`clang`, `clang++`) with the RISC-V backend | `clang` | Compile the kernel and user programs. Clang 18.1.3 couldn't compile the `std::span` code in Station 3. Use 20 or later. |
| LLD (`ld.lld`) | `lld` | Link the object files into a kernel. |
| LLVM binary utilities (`llvm-objdump`, `llvm-readelf`, `llvm-nm`) | `llvm`, installed with `clang` | Inspect symbols and machine instructions in object files. |
| The sanitizer runtime matching Clang | `compiler-rt`, installed with `clang` | Starting in Station 2, our tests on Linux check memory accesses. |
| CMake 3.22 or later and Ninja | `cmake`, `ninja` | Read the project configuration and run the build. |
| QEMU (`qemu-system-riscv64`) | `qemu-system-riscv` | Emulate an RV64 board and run the bundled OpenSBI firmware. |
| GDB with RISC-V support | `gdb` | Stop at the kernel entry point and see which line the processor has reached. |
| Bare-metal RV64 GCC with libstdc++ | `riscv64-elf-gcc`, which pulls in `riscv64-elf-binutils` | Supply the C++ standard library headers from Station 2 on. Clang still does the compiling. |

On Arch, one command installs the lot:

```bash
sudo pacman -S clang lld cmake ninja gdb qemu-system-riscv riscv64-elf-gcc
```

On Ubuntu or another distribution, you'll have to look up the commands or ask an AI. If you'd like to contribute installation instructions for cppos on your system, that would be very welcome.

One heads-up for Ubuntu users. The `gcc-riscv64-unknown-elf` package in the repository doesn't ship libstdc++. Its `riscv64-unknown-elf-g++` can't even find `<memory>`, so from Station 2 on, configuration stops at the header check. I tested xPack's riscv-none-elf-gcc 14.3.0-1. Its `riscv-none-elf-g++` includes C++ headers for the rv64imac/lp64 multilib, and all 72 tests across the thirteen stations passed. That's what CI uses, too. If your distribution doesn't provide a bare-metal GCC with C++ support, you can take the same route.

## Booting cppos on your own computer

Open a terminal at the repository root. Let's go straight to the kernel from Station 13:

```bash
cd code/volumn_codes/vol8-labs/cppos/ch13-isolation
cmake -B build -S .
cmake --build build --target run
```

::: details Compare your build log and QEMU output with mine

First, configure the project:

```terminal
❯ cmake -B build -S .
-- The CXX compiler identification is Clang 23.1.7
-- The ASM compiler identification is Clang with GNU-like command-line
-- Found assembler: /usr/sbin/clang
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/sbin/clang++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (0.3s)
-- Generating done (0.2s)
-- Build files have been written to: /home/charliechen/Tutorial_AwesomeModernCPP/code/volumn_codes/vol8-labs/cppos/ch13-isolation/build
```

Now fire it up:

```terminal
❯ cmake --build build --target run
[  2%] Building CXX object CMakeFiles/kernel_runtime.dir/boot/user.cpp.o
[  4%] Building CXX object CMakeFiles/kernel_runtime.dir/user/runtime/runtime.cpp.o
[  6%] Building CXX object CMakeFiles/kernel_runtime.dir/base/bytes.cpp.o
[  9%] Building ASM object CMakeFiles/kernel_runtime.dir/kernel/device/rv64/cpu.S.o
[  9%] Built target kernel_runtime
[ 11%] Generating generated/scripts/user.ld
[ 11%] Built target user.ld_script
[ 13%] Building CXX object CMakeFiles/kernel_app_write.dir/user/commands/write.cpp.o
[ 13%] Linking CXX executable kernel-programs/write.elf
[ 13%] Built target kernel_app_write
[ 16%] Generating generated/scripts/kernel.ld
[ 16%] Built target kernel.ld_script
[ 18%] Building CXX object CMakeFiles/kernel_app_busy.dir/user/diagnostics/busy.cpp.o
[ 20%] Linking CXX executable kernel-programs/busy.elf
[ 20%] Built target kernel_app_busy
[ 23%] Building CXX object CMakeFiles/kernel_app_cat.dir/user/commands/cat.cpp.o
[ 23%] Linking CXX executable kernel-programs/cat.elf
[ 23%] Built target kernel_app_cat
[ 25%] Building CXX object CMakeFiles/kernel_app_check.dir/user/diagnostics/check.cpp.o
[ 27%] Linking CXX executable kernel-programs/check.elf
[ 27%] Built target kernel_app_check
[ 30%] Building CXX object CMakeFiles/kernel_app_fault.dir/user/diagnostics/fault.cpp.o
[ 32%] Linking CXX executable kernel-programs/fault.elf
[ 32%] Built target kernel_app_fault
[ 32%] Building CXX object CMakeFiles/kernel_app_hello.dir/user/commands/hello.cpp.o
[ 34%] Linking CXX executable kernel-programs/hello.elf
[ 34%] Built target kernel_app_hello
[ 37%] Building CXX object CMakeFiles/kernel_app_init.dir/user/system/init.cpp.o
[ 39%] Linking CXX executable kernel-programs/init.elf
[ 39%] Built target kernel_app_init
[ 41%] Building CXX object CMakeFiles/kernel_app_ls.dir/user/commands/ls.cpp.o
[ 44%] Linking CXX executable kernel-programs/ls.elf
[ 44%] Built target kernel_app_ls
[ 44%] Building CXX object CMakeFiles/kernel_app_mark.dir/user/diagnostics/mark.cpp.o
[ 46%] Linking CXX executable kernel-programs/mark.elf
[ 46%] Built target kernel_app_mark
[ 48%] Building CXX object CMakeFiles/kernel_app_mem.dir/user/commands/mem.cpp.o
[ 51%] Linking CXX executable kernel-programs/mem.elf
[ 51%] Built target kernel_app_mem
[ 53%] Building CXX object CMakeFiles/kernel_app_ps.dir/user/commands/ps.cpp.o
[ 55%] Linking CXX executable kernel-programs/ps.elf
[ 55%] Built target kernel_app_ps
[ 55%] Building CXX object CMakeFiles/kernel_app_shell.dir/user/system/shell.cpp.o
[ 58%] Linking CXX executable kernel-programs/shell.elf
[ 58%] Built target kernel_app_shell
[ 60%] Building CXX object CMakeFiles/kernel_app_test.dir/user/diagnostics/test.cpp.o
[ 62%] Linking CXX executable kernel-programs/test.elf
[ 62%] Built target kernel_app_test
[ 65%] Generating kernel-programs/images.S
[ 67%] Building CXX object CMakeFiles/kernel.dir/kernel/memory/pages.cpp.o
[ 67%] Building CXX object CMakeFiles/kernel.dir/kernel/memory/space.cpp.o
[ 69%] Building CXX object CMakeFiles/kernel.dir/kernel/process/elf.cpp.o
[ 72%] Building CXX object CMakeFiles/kernel.dir/kernel/process/load.cpp.o
[ 74%] Building CXX object CMakeFiles/kernel.dir/kernel/process/process.cpp.o
[ 76%] Building CXX object CMakeFiles/kernel.dir/kernel/fs/ramfs.cpp.o
[ 76%] Building ASM object CMakeFiles/kernel.dir/kernel-programs/images.S.o
[ 79%] Building ASM object CMakeFiles/kernel.dir/boot/boot.S.o
[ 81%] Building CXX object CMakeFiles/kernel.dir/boot/kernel.cpp.o
[ 83%] Building ASM object CMakeFiles/kernel.dir/kernel/device/rv64/trap.S.o
[ 86%] Building ASM object CMakeFiles/kernel.dir/kernel/device/rv64/cpu.S.o
[ 88%] Building CXX object CMakeFiles/kernel.dir/base/bytes.cpp.o
[ 88%] Building CXX object CMakeFiles/kernel.dir/kernel/core/dispatch.cpp.o
[ 90%] Building CXX object CMakeFiles/kernel.dir/kernel/drivers/console.cpp.o
[ 93%] Building CXX object CMakeFiles/kernel.dir/kernel/drivers/output.cpp.o
[ 95%] Building CXX object CMakeFiles/kernel.dir/kernel/drivers/timer.cpp.o
[ 97%] Building CXX object CMakeFiles/kernel.dir/kernel/fs/files.cpp.o
[ 97%] Building CXX object CMakeFiles/kernel.dir/kernel/memory/page_access.cpp.o
[100%] Linking CXX executable kernel.elf
[100%] Built target kernel

OpenSBI v1.8.1
   ____                    _____ ____ _____
  / __ \                  / ____|  _ \_   _|
 | |  | |_ __   ___ _ __ | (___ | |_) || |
 | |  | | '_ \ / _ \ '_ \ \___ \|  _ < | |
 | |__| | |_) |  __/ | | |____) | |_) || |_
  \____/| .__/ \___|_| |_|_____/|____/_____|
        | |
        |_|

Platform Name               : riscv-virtio,qemu
Platform Features           : medeleg
Platform HART Count         : 1
Platform HART Protection    : pmp
Platform IPI Device         : aclint-mswi
Platform Timer Device       : aclint-mtimer @ 10000000Hz
Platform Console Device     : uart8250
Platform HSM Device         : ---
Platform PMU Device         : ---
Platform Reboot Device      : syscon-reboot
Platform Shutdown Device    : syscon-poweroff
Platform Suspend Device     : ---
Platform CPPC Device        : ---
Firmware Base               : 0x80000000
Firmware Size               : 321 KB
Firmware RW Offset          : 0x40000
Firmware RW Size            : 65 KB
Firmware Heap Offset        : 0x47000
Firmware Heap Size          : 37 KB (total), 0 KB (reserved), 12 KB (used), 23 KB (free)
Firmware Scratch Size       : 4096 B (total), 1464 B (used), 2632 B (free)
Runtime SBI Version         : 3.0
Standard SBI Extensions     : time,rfnc,ipi,base,hsm,srst,pmu,dbcn,fwft,legacy,dbtr,sse
Experimental SBI Extensions : none

Domain0 Name                : root
Domain0 Boot HART           : 0
Domain0 HARTs               : 0*
Domain0 Region00            : 0x0000000080040000-0x000000008005ffff M: (F,R,W) S/U: ()
Domain0 Region01            : 0x0000000080000000-0x000000008003ffff M: (F,R,X) S/U: ()
Domain0 Region02            : 0x0000000000100000-0x0000000000100fff M: (I,R,W) S/U: (R,W)
Domain0 Region03            : 0x0000000010000000-0x0000000010000fff M: (I,R,W) S/U: (R,W)
Domain0 Region04            : 0x0000000002000000-0x000000000200ffff M: (I,R,W) S/U: ()
Domain0 Region05            : 0x000000000c400000-0x000000000c5fffff M: (I,R,W) S/U: (R,W)
Domain0 Region06            : 0x000000000c000000-0x000000000c3fffff M: (I,R,W) S/U: (R,W)
Domain0 Region07            : 0x0000000000000000-0xffffffffffffffff M: () S/U: (R,W,X)
Domain0 Next Address        : 0x0000000080200000
Domain0 Next Arg1           : 0x0000000087e00000
Domain0 Next Mode           : S-mode
Domain0 SysReset            : yes
Domain0 SysSuspend          : yes

Boot HART ID                : 0
Boot HART Domain            : root
Boot HART Priv Version      : v1.12
Boot HART Base ISA          : rv64imafdch
Boot HART ISA Extensions    : sstc,zicntr,zihpm,zicboz,zicbom,sdtrig,svadu
Boot HART PMP Count         : 16
Boot HART PMP Granularity   : 2 bits
Boot HART PMP Address Bits  : 54
Boot HART MHPM Info         : 16 (0x0007fff8)
Boot HART Debug Triggers    : 2 triggers
Boot HART MIDELEG           : 0x0000000000001666
Boot HART MEDELEG           : 0x0000000000f4b509
cppos>
```

:::

Your output might look a little different. As long as you see the `cppos>` prompt at the end, the build worked.

::: details What the shell does after you type hello

Type `hello` at the `cppos>` prompt, hit Enter, and see what appears.

```text
cppos> hello
hello from user
```

Here `cppos>` is the prompt. `hello` is the name of the program we want to run. In fact, another program started before `hello`: the shell, or command interpreter. It printed `cppos>` and then waited for you to type a command.

Easy enough. Why not put an `if` in the shell? If it reads `hello`, just print `hello from user` and wait for the next command.

As it happens, that's exactly how the `help` command in cppos prints its help text. But suppose I want to tweak the example from Volume 1 to ask your name before saying hello. Should I have to edit the shell to do that?

So we made `hello` a separate program. What's the shell doing while it runs? When the prompt comes back, type `ps`. It lists programs that are running and those waiting for others. I ran `ps` right after booting this time. If you've already run `hello`, the number at the start of your last line will be higher than mine.

```text
cppos> ps
pid state name
1 waiting init
2 waiting shell
4 running ps
```

Yep, that's what `ps` printed when I tried it.

:::

Ready to try it yourself? [Station 1: Getting the Kernel Running](./ch01-boot/index.md) lays out the experiment. Once you've got the tools above, let's [boot the kernel for the first time](./ch01-boot/01-first-boot.md) and see what happens if we change the shutdown code.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="The QEMU Project Developers" title="RISC-V System emulator" url="https://www.qemu.org/docs/master/system/target-riscv.html" />
<ReferenceItem :id="2" author="Awesome Embedded Learning Studio" title="Cinux-Book" url="https://github.com/Awesome-Embedded-Learning-Studio/Cinux-Book" />
</ReferenceCard>
