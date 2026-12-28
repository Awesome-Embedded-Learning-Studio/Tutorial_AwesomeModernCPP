---
title: "操作系统是什么，咱们要做多大"
description: "从 main 把 0 返回给谁出发，讲清操作系统替程序管哪几样东西，几笔历史，再看 cppos 这十三站要把哪几块做出来。"
chapter: 1
order: 0
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 操作系统是什么，咱们要做多大

虽然说啊，虽然说，你现在可以在互联网上找到一大堆操作系统历史的博客，和讲解`WHAT IS AN OPERATING SYSTEM`的文章。这里可以去看看`osdev`，之前自己手搓的时候，很多Reference就是笔者参考的。可以手头准备一下：[OSDev](https://wiki.osdev.org/Expanded_Main_Page)

但是这一次，笔者希望从一个不太一样的角度，带你切入进来了解OS。现在，请您回到第一卷的hello world中。。。哦，你懒得回，没事，我写！

```cpp
#include <iostream>

int main()
{
    std::println("Hello, world!");
    return 0;
}
```

咱们这个Return 0，我不知道多少人曾经好奇过。给谁看呢？答案是给你背后默默干活的操作系统看的。

操作系统：兄弟们默默干活多年，你终于注意到你了。

对的，下面拆你。

咱们呢在终端敲下我们的demo二进制，一个`./demo`下去（假设你愉快的g++ -o demo demo.cpp了，这个都看不懂自行到卷一），你的终端吐出来"hello wolrd"，中间其实跨越了相当漫长的步骤。做好咯！我要开始念经！

您的操作系统读取了您跟操作系统提供的shell环境下通过键盘驱动送进来的字符，哦，点，杠，D, E, M, O，这几个玩意的，然后跑到对应的磁盘上喊一嗓子：“磁盘兄，来找到这个这个啥啥啥路径下的demo文件！”，磁盘咔咔吐出来，操作系统给他反手丢到了一个进程去，兄弟你去跟CPU对打。然后加载到内存中CPU嘎嘎嘎嘎的读取进来，执行代码，然后搞完了回来，进程扬了，恭恭敬敬的指挥shell打出来新的一行。

中间这个代理商，干这些活的程序就是**操作系统**。您平时用的 Linux、Windows、macOS 都是操作系统，它们替每一个程序做这些事。操作系统里负责管理处理器、内存这些资源的那部分代码，咱们叫它**内核**。您敲命令用的 shell 也是一个普通的程序，它自己没有本事直接碰磁盘和内存，它得请内核帮忙。程序请内核办事的入口叫**系统调用**，往后咱们要亲手写一个。

## 操作系统替程序管哪几样东西

尽管这样说，一些懂得计算机体系架构的朋友会哈气，但是我还是要这样说：您把一台电脑想成几样东西：一个处理器，一块内存，几个外设。程序想用它们，可这几样东西都只有一个，程序却有一大堆。

一颗处理器的逻辑核心一次只能执行一个程序的指令。您同时开着浏览器和音乐播放器，是因为操作系统让它们轮流用处理器，每个程序跑一小段就换下一个，快得您看不出来。

为了方便，咱们把程序的一次运行叫一个**进程**，操作系统得记住每个进程跑到了哪儿、下一次轮到谁。

对于操作系统而言，内存也只有一块。每个程序都以为自己独占着从 0 开始的一大片地址，实际上是操作系统在处理器帮忙下，把每个进程的地址翻译到真正的物理内存上的不同角落。这层翻译叫**页表**，往后咱们要亲手填一张。也是超级容易翻车的一张。

外设更是如此。屏幕只有一个，键盘只有一个，磁盘上的文件放在哪儿只有操作系统知道。程序想读一个文件，它拿到的是一个名字，操作系统替它去磁盘上找。这就是**文件系统**。

所以一个操作系统说到底管四样：进程、内存、文件、系统调用。您在终端里敲 `cat note | grep hello`，操作系统就同时干了这四件事：起了两个进程，给它们各自一片内存，替 `cat` 打开了 `note` 这个文件，中间那根管道则是两个进程通过系统调用递数据。

## 欸，这个玩意咋来的

操作系统不是一开始就长这样的。我不管在哪个教学项目中谈论操作系统，我都必须要讲解一下操作系统的历史，笔者曾经就发现因为不懂操作系统的历史，所以总是搞不懂一些概念。我不希望新手们一样被绕进去——操作系统本身很有意思！

最早的电脑一次只跑一个程序，操作员把一叠卡片塞进去，等它跑完再换下一叠。到了上世纪六十年代，一台机器贵得让几个程序排队等太可惜了，人们就想让多个程序同时待在内存里，这个等输入的时候那个用处理器，这叫**多道程序设计**。进程、调度这些概念就是那会儿来的。

一九六九年夏天，贝尔实验室的 Ken Thompson 在一台闲着的 PDP-7 上写了一个小系统，Dennis Ritchie 很快加入进来。它比当时那些庞大的系统小得多，一九七三年他们又用刚发明的 C 语言重写了一遍，换一台机器只要重新编译。这就是 Unix。今天您用的 Linux 和 macOS，手机上的 Android 和 iOS，往上数都能数到它，所以您可以叫unix一个老祖宗了。<RefLink :id="1" preview="Salus 记录 Thompson 一九六九年夏在 PDP-7 上写出 Unix 的原型。" /><RefLink :id="2" preview="Ritchie 和 Thompson 的简史：一九七三年用 C 重写，保持系统小而简单。" />

到了一九九一年，赫尔辛基大学的学生 Linus Torvalds 受一个教学用的小系统 Minix 启发，自己写了一个能在 386 电脑上跑的类 Unix 内核，八月他在新闻组上发帖说这只是个爱好，十月就把源码放了出来。这个内核和 GNU 项目早就备好的编译器、shell 等工具合在一起，就是今天的 Linux。<RefLink :id="3" preview="Torvalds 一九九一年十月在 comp.os.minix 上宣布 Linux 内核的帖子原文。" />

当然，这些操作系统跑的都是x86，市面上跑的OS都是x86。欸！我们不是，我们跑在RISC-V的CPU上

> 笔者跟群友交流了一下，额，很简单，x86的历史遗产太多了，我不想再boot阶段白扯一大堆其实今天完全不使用的特性。比如说Intel架构手册早就说了，我们开机直接进影子模式，谁跟你两实模式的。没必要讲解完全过时的features。。。

RISC-V！（不是瑞克五=-=）二零一零年五月诞生在伯克利的并行计算实验室，Krste Asanović 教授带着两个研究生 Yunsup Lee 和 Andrew Waterman，原本只想做一个三个月的小项目。它是一套开源的指令集，谁都可以照着它造处理器，咱们用 QEMU 模拟的就是这样一台机器。<RefLink :id="4" preview="RISC-V International 自己记录的起源：二零一零年五月，伯克利 Par Lab。" />

还有一条线跟咱们更近。您的路由器、手环、汽车里的控制器，里头也都跑着操作系统，它们比 Linux 小得多，有的连文件系统和 shell 都没有，只管管进程和内存。咱们要写的 cppos 就在这个量级上，不过它有 shell，也能读文件，只是每一样都做到刚好够用为止。

## 咱们的 cppos 要做多大

[项目导读](../index.md)里您见过的那个 `cppos>` 提示符，就是咱们要做出来的东西。它跑在一台 QEMU 模拟的 RISC-V 机器上，一个处理器核心，128 MiB 内存，一个串口当屏幕和键盘。十三站走完，您手里有一个这样的操作系统：

- 第 1 站让内核跑起来。开机、设栈、清零、调进 C++，再用固件提供的接口往串口打字和关机。
- 第 2、3 站管内存。把物理内存切成一页一页借出去还回来，再填一张页表，让每个进程看到自己的地址。
- 第 4 站讲特权级。处理器分 Supervisor 态和用户态，用户程序想请内核办事得通过 `ecall` 陷入内核，这是系统调用的入口。
- 第 5 到 8 站管进程。把一个 ELF 文件装进内存变成进程，定义系统调用，让两个进程轮流跑，再让父进程等子进程退出。
- 第 9 站讲调度。用定时器中断打断正在跑的进程，让内核每隔一段时间换一个。
- 第 10 到 12 站管文件。做一个只存在于内存里的小文件系统，给它加上读写，最后写一个 shell 读您的命令、按名字启动程序。
- 第 13 站做故障隔离。一个进程出了错，内核收回它，别的进程照常跑。

您回头再看看开头那条 `./demo`，在 cppos 里就是您敲 `hello`：shell 把程序名交给内核，内核在文件系统里找到映像，给它一片内存装进去，切到用户态让它跑，`hello` 请内核把字打到串口上，退出以后内核通知 shell，shell 再打出 `cppos>`。一条命令，从应用程序这头读到内核那头，每一行都是您自己写的。

咱们不做的也有不少：多核、网络、图形界面、真正的磁盘驱动，这些留给姊妹项目 Cinux-Book，那边从 x86-64 电脑开机的第一扇区写起，连桌面都做出来了。cppos 只想小到能顺着一条命令读到底。

工具怎么装，写在[项目导读](../index.md#动手之前要备好的工具)里。装好了咱们就[去启动第一个内核](./01-first-boot.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="Peter H. Salus" title="A Quarter Century of UNIX" url="https://ia800304.us.archive.org/35/items/aquartercenturyofunixpeterh.salus_201910/A%20Quarter%20Century%20of%20UNIX%20-%20Peter%20H.%20Salus.pdf" />
  <ReferenceItem :id="2" author="Dennis M. Ritchie and Ken Thompson" title="The UNIX System: A Simplified History" url="https://people.computing.clemson.edu/~mark/322/Unix_Ritchie_and_Thompson.pdf" />
  <ReferenceItem :id="3" author="Linus Torvalds" title="Free minix-like kernel sources for 386-AT (comp.os.minix, 1991-10-05)" url="http://archive.kernel.org/oldlinux/download/linux-devel.pdf" />
  <ReferenceItem :id="4" author="RISC-V International" title="About RISC-V: History" url="https://riscv.org/about/" />
</ReferenceCard>
