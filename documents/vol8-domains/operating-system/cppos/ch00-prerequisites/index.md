---
title: "第 0 站：先把 RISC-V 和这台虚拟机认一遍"
description: "写内核之前，把后面十三站要用到的 RISC-V 知识先过一遍：指令集和编译选项、32 个整数寄存器、反汇编怎么读、.S 文件怎么读、三个特权级和它们的寄存器、陷入和 SBI。"
chapter: 0
order: 0
sidebar_order: 0
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 0 站：先把 RISC-V 和这台虚拟机认一遍

您在[项目导读](../index.md)里看到了 `cppos>`，也看到了开机时刷过去的那一大段 OpenSBI 横幅。那段横幅里的每一行，后面十三站都会用到，可咱们到了那儿总是要用到哪讲到哪，讲到一半还得停下来解释什么叫 Supervisor 态、什么叫 CSR。所以笔者想在动笔写内核之前，单独开这么一站，把这些东西先认一遍。

这一站不讲 C++，也不写内核。您要是已经写过 RISC-V 的汇编，或者读过特权规范，可以直接去[第 1 站](../ch01-boot/index.md)。您要是只在课本上见过 x86 的汇编，甚至一行汇编都没读过，那就请您从头看，六篇都不长，每篇只解决一个问题，末尾有一个几分钟能做完的小实验。

<ChapterNav variant="sub">
  <ChapterLink href="01-isa-and-march">rv64imac_zicsr_zifencei，这一串字母选了哪些指令？</ChapterLink>
  <ChapterLink href="02-registers">a0 和 x10 是同一个寄存器吗？32 个整数寄存器各管什么</ChapterLink>
  <ChapterLink href="03-read-objdump">反汇编里的地址、机器码和伪指令，怎么对着读？</ChapterLink>
  <ChapterLink href="04-asm-file">一个 .S 文件从上到下：节、标签、宏，还有 sfence.vma</ChapterLink>
  <ChapterLink href="05-privilege-csr">三个特权级，各自的寄存器谁能动？</ChapterLink>
  <ChapterLink href="06-trap-sbi">ecall 一执行，处理器替咱们做了哪几件事？</ChapterLink>
</ChapterNav>

## 动手之前，先给实验找个地方

这一站的实验全是不用改内核的小玩意，咱们统一放在 `~/cppos-lab/lab` 下面，第一站开始手写的工程放在 `~/cppos-lab/mine`，别混在一起。您在 Linux 终端里敲一句：

```bash
mkdir -p ~/cppos-lab/lab
```

工具还是[首页那张表](../index.md#动手之前要备好的工具)里的那几样，不用再装别的。

第二篇、第五篇和第六篇要拿一个做好的内核当观察对象，咱们用[第 13 站的参考工程](../ch13-isolation/index.md)，它是十三站做完以后的样子。请您把它复制一份出来，路径里有 `code` 和 `documents` 的那一层就是仓库根目录。

```bash
cp -r code/volumn_codes/vol8-labs/cppos/ch13-isolation ~/cppos-lab/reference13
cd ~/cppos-lab/reference13
cmake -S . -B build -G Ninja -DBUILD_TESTING=OFF
cmake --build build --target kernel
ls build/kernel.elf
```

您看到 `ls` 列出了 `build/kernel.elf`，这份内核就可以反复拿来调试了。第一站复制的是另一个工程，放在 `~/cppos-lab/reference`，两边不冲突。

## 六篇各解决什么问题

[rv64imac_zicsr_zifencei，这一串字母选了哪些指令](./01-isa-and-march.md)？咱们每次编译都带着 `-march=rv64imac_zicsr_zifencei -mabi=lp64`，第一篇把每个字母对应到哪类指令，再对着 OpenSBI 横幅里的 `Base ISA` 看看咱们少选了什么、为什么敢少。同一个加法函数用 `rv64i` 和 `rv64imac` 各编一遍，您会看到 `ret` 从 4 字节缩成了 2 字节。

[a0 和 x10 是同一个寄存器吗](./02-registers.md)？32 个整数寄存器有两套名字，编译器和反汇编用的是 `a0`、`sp` 这种别名。第二篇给出完整的对照表，说清哪些寄存器调函数时会被冲掉、哪些不会，再看一个有 9 个参数的函数，第 9 个参数是怎么被放到栈上的。第四站把寄存器排进 `Context` 结构时，就是照着这张表的编号排的。

[反汇编里的地址、机器码和伪指令怎么读](./03-read-objdump.md)？后面每一站都要看 `llvm-objdump` 的输出。第三篇教您分清四列各是什么，怎么从机器码的低两位判断一条指令是 2 字节还是 4 字节，还有 `la`、`call`、`ret` 这些写起来顺手、编出来却找不到的伪指令到底变成了什么。

[一个 .S 文件从上到下都写了什么](./04-asm-file.md)？这是本站唯一一篇专门讲汇编的。`.section` 引号里的 `ax`、`1b` 和 `1f`、`.macro` 和 `.irp`，还有 `sfence.vma` 和 `fence.i`，这些在第一站和第四站的 `.S` 文件里都会出现，咱们先把语法认一遍，再拿第四站的 `trap.S` 编出来，数一数一个宏展开成了多少条指令。

[三个特权级，各自的寄存器谁能动](./05-privilege-csr.md)？CSR 不在内存里，有自己的一套编号。第五篇把内核会碰的 S 态寄存器列成一张表，把 M 态那几个认个脸，再对着横幅里的 `MEDELEG` 和 `MIDELEG` 算一算固件把哪些异常交给了咱们。笔者还会让咱们在 Supervisor 态故意读一次 `mstatus`，看看会怎样。

[ecall 一执行，处理器替咱们做了哪几件事](./06-trap-sbi.md)？咱们请求关机、用户程序请求内核帮忙，用的都是同一条 `ecall`。第六篇说清 SBI 的约定、陷入时硬件自动填的几个寄存器、`sret` 怎么还原，再拿第五篇那份内核在 GDB 里停几次，看用户程序的 `ecall` 报的是 8，定时器报的是 `0x8000000000000005`。

## 手册怎么翻

后面各篇的 `<RefLink>` 都指向 RISC-V 的官方规范。规范分好几本，知道去哪本里找能省不少时间，笔者把自己翻的办法列在下面。

| 想查什么 | 翻哪本 | 哪一章 |
| --- | --- | --- |
| 某条指令干什么、机器码怎么编 | 非特权规范 | RV64I 基础整数指令集、C 压缩指令、Zicsr 和 Zifencei |
| 某个 CSR 的每一位、scause 的编号表 | 特权规范 | 机器态一章和 Supervisor 态一章 |
| 寄存器别名、参数怎么传、栈怎么对齐 | psABI | 寄存器约定和过程调用约定 |
| SBI 的扩展号、功能号、错误码 | SBI 规范 | 二进制编码、传统扩展、TIME 扩展 |
| 伪指令展开成什么、`.section` 的标志 | 汇编程序员手册 | 伪指令表和指令 directive 表 |

规范都是英文的，不用从头读。您带着一个具体的问题去，比如"scause 的第 8 位是 1 表示什么"，翻到 Supervisor 态一章的 `scause` 小节，表里一行就是答案。

现在请您打开终端，咱们从[那一串字母](./01-isa-and-march.md)开始。
