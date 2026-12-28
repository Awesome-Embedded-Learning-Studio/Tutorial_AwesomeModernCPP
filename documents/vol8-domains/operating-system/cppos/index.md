---
title: "cppos：用 C++ 写一个小小的操作系统"
description: "打印完 Hello, C++! 以后，终端里怎么又能敲命令了？咱们在 QEMU 模拟的 64 位 RISC-V 机器上，用 C++ 写个小操作系统试试。"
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
---

<CpposHome />

::: details 笔者为什么想写一个小小的操作系统？

> 实际上，这个名称是我随意取的，别介意，最开始的时候，是2026年的圣诞节，OpenAI大搞重置，我正在发愁没有一个比较好的入手点来一个稍微有趣一点的工程，给大伙做一点结课作业。不能太难，也不能一个文件搞完。还好6.3-Astra的能力终于足够勉强的完成一个还可以的传统项目。我就决定，行。让他“蒸馏”一个我之前搞的一个马拉松级别的工程：Cinux。造一个超级简单和迷你的小OS吧！造到可以用就好。这就是这个项目的由来。
>
> 别怕，虽然最开始是AI写的，但是很遗憾，不管我给予他多强的约束，写出来的东西总是一言难尽的。所以经过我自己手改一轮。哦，终于是一个正常的，人可读的工程了。起码我交出去的时候我能说哦你说这个啊，巴拉巴拉巴拉的说一会。

在前七卷，您已经准备好了相当多不错的基础知识，所以你来到了这里，可能是出于操作系统的兴趣，可能是出于我也不到啊这是哪里的迷惑。没事，坐下来，打开你的终端，或者，如果您还在这个LLM时代中保留IDE，或者是像我一样还有VSCode这种文本编辑器的话，来，打开它。

打开之前请您看一眼[第 0 站](./ch00-prerequisites/index.md)。后面十三站要用到的 RISC-V 知识，指令集、寄存器、特权级、陷入，都在那里先认了一遍。您要是写过 RISC-V 的汇编，跳过它也不耽误事，碰到不认识的指令和寄存器再回头查。

:::

## 动手之前要备好的工具

::: details 网页里怎么运行？和在电脑上运行有什么区别？

点一下「启动」，等终端里出现 `cppos>`，敲 `hello` 再按回车。看到 `hello from user` 了吗？再敲个 `ls`，看看咱们还给这个小系统写了哪些程序。玩完了，敲 `exit` 关机。

默认跑的是第 13 站。您也可以从下拉菜单里选前面的内核。前 11 站的程序跑完就关机了，到了第 12 站，咱们才写出能接收命令的 Shell。切换到另一站会重新开机，您在里面写的文件也就没了。

网页里用 [micro-forge](https://github.com/Awesome-Embedded-Learning-Studio/micro-forge) 模拟 RISC-V 处理器，直接从内核入口开始跑，所以看不到下面 QEMU 启动时那几屏 OpenSBI 的输出。要改代码再编译，就得在自己的电脑上准备好下面这些工具了。

:::

下表的包名是 Arch Linux 的，别的发行版请对着自己电脑上的包管理器查。

| 工具                                                           | Arch 的包                                          | 用来做什么                                                                        |
| -------------------------------------------------------------- | -------------------------------------------------- | --------------------------------------------------------------------------------- |
| Clang（`clang`、`clang++`），带 RISC-V 后端                    | `clang`                                            | 编译内核和用户程序。Clang 18.1.3 编不过第三站的 `std::span`，请用 20 或更新的版本 |
| LLD（`ld.lld`）                                                | `lld`                                              | 把编译出来的目标文件链接成内核                                                    |
| LLVM 的二进制工具（`llvm-objdump`、`llvm-readelf`、`llvm-nm`） | `llvm`，装 `clang` 时自动带上                      | 看目标文件里的符号和机器指令                                                      |
| Clang 配套的 sanitizer 运行库                                  | `compiler-rt`，装 `clang` 时自动带上               | 第二站起，Linux 上的测试要给程序加内存检查                                        |
| CMake 3.22 或更新、Ninja                                       | `cmake`、`ninja`                                   | 读工程配置、执行构建                                                              |
| QEMU（`qemu-system-riscv64`）                                  | `qemu-system-riscv`                                | 模拟 RV64 开发板，自带的 OpenSBI 固件也一起用                                     |
| 能调 RISC-V 的 GDB                                             | `gdb`                                              | 停在内核入口，看处理器执行到了哪一行                                              |
| 带 libstdc++ 的 RV64 裸机 GCC                                  | `riscv64-elf-gcc`，自动带上 `riscv64-elf-binutils` | 第二站起提供 C++ 标准库头文件，编译的还是 Clang                                   |

对于 Arch 上一条命令装齐：

```bash
sudo pacman -S clang lld cmake ninja gdb qemu-system-riscv riscv64-elf-gcc
```

对于Ubuntu，或者是其他的指令，需要您自己查询一下，或者问一下AI。如果有好心人愿意补充一下cppos这里的安装，那也很好了。

Ubuntu 的读者有一件事得先说清。仓库里那个 `gcc-riscv64-unknown-elf` 没带 libstdc++，`riscv64-unknown-elf-g++` 连 `<memory>` 都找不到，第二站起配置会停在要头文件那一步。笔者实测过 xPack 的 riscv-none-elf-gcc 14.3.0-1，它的 `riscv-none-elf-g++` 带着 rv64imac/lp64 这套 multilib 的 C++ 头文件，十三站的 72 项测试全部通过，CI 跑的也是它。别的发行版装不上带 C++ 的裸机 GCC，也可以走这条路。

## 在自己的电脑上启动 cppos

在仓库根目录打开终端，咱们直接跑第 13 站的内核：

```bash
cd code/volumn_codes/vol8-labs/cppos/ch13-isolation
cmake -B build -S .
cmake --build build --target run
```

::: details 对照笔者的编译记录和 QEMU 启动输出

我们首先配置一下工程：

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

然后直接点火：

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

欸，输出上可能会有点小差距，但是别担心，都一样，只要看到最后的这个`cppos>`的前导，您就是构建成功了。

::: details 敲下 hello 以后，Shell 在做什么？

咱们就在 `cppos>` 后面敲 `hello`，您按一下回车，看看屏幕上多了些什么。

```text
cppos> hello
hello from user
```

这里的 `cppos>` 是提示符，后面的 `hello` 才是咱们要运行的程序名。其实还有个程序在 `hello` 之前就跑起来了，咱们叫它 shell（命令解释器）。那个 `cppos>` 就是它打印的，打完了它就等着读您敲进来的命令。

那好办啊，咱们在 shell 里加个判断。如果读到了 `hello`，咱们就让 shell 自己把 `hello from user` 打印出来，然后接着等您敲下一条命令不就得了？

您还别说，cppos 里打印帮助信息的命令 `help` 就是这么写的。不过笔者要是想把卷一的例子改一改，多问您一句叫什么名字，再跟您打招呼，难道还得去改 shell 的代码吗？

所以咱们把 `hello` 单独写成了一个程序。那它跑起来的时候，shell 又在干什么？等提示符回来了，请您敲个 `ps`。咱们用它把正在运行和等着别人的程序都列出来。笔者这次开机就运行了 `ps`，您要是已经跑过 `hello`，最后一行开头的数就会比笔者的大。

```text
cppos> ps
pid state name
1 waiting init
2 waiting shell
4 running ps
```

嗯，这个就是笔者跑完样例之后的ps的运行输出。

:::

看起来还不错？想自己试试看了？您可以到[第 1 站：让内核运行起来](./ch01-boot/index.md)看看咱们怎么安排这次实验。动手之前，先把上面说的工具备好，咱们就去[第一次启动](./ch01-boot/01-first-boot.md)，把关机的代码改掉试试。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="The QEMU Project Developers" title="RISC-V System emulator" url="https://www.qemu.org/docs/master/system/target-riscv.html" />
<ReferenceItem :id="2" author="Awesome Embedded Learning Studio" title="Cinux-Book" url="https://github.com/Awesome-Embedded-Learning-Studio/Cinux-Book" />
</ReferenceCard>
