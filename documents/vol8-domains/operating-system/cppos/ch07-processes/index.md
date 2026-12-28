---
title: "第 7 站：让多个进程轮流运行"
description: "同一份 worker 在单核上运行两次，各自从 Yield 返回，退出后把用过的页还给页池。"
chapter: 7
order: 0
sidebar_order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 7 站：让多个进程轮流运行

[上一站](../ch06-syscalls/index.md)咱们请内核帮忙，往串口上写了一句 `hello from user`。这回笔者想让程序写完第一行以后停一会儿，咱们换个进程来写第二行。可要是它俩用的恰好是同一份程序，咱们怎么知道刚才说话的是哪一个？

咱们把 `worker` 启动两次。笔者给头一个进程传了个 `A` 当名字，给后一个传的是 `B`。您在第一个 `running` 后面找找，紧跟着它的那句是谁写的？这是笔者在单核 QEMU 里跑完的串口末尾：

```text
A: running
B: running
A: resumed
B: resumed
all processes reaped, free pages: 256
```

您继续在 Linux 里改 `~/cppos-lab/mine`，接着第六站的 C++23 工程往下写。咱们用 `build-07` 构建。临时试验咱们放在 `~/cppos-lab/lab`，这样您改坏了试验也不耽误接着写内核。

<ChapterNav variant="sub">
  <ChapterLink href="01-process-table">同一个程序跑两回，进程表里记几份？</ChapterLink>
  <ChapterLink href="02-spawn">按名字找程序，给第一个进程发 1 号</ChapterLink>
  <ChapterLink href="03-yield">调用 Yield，把处理器让给别人</ChapterLink>
  <ChapterLink href="04-round-robin">轮到谁了？换上它的寄存器和页表</ChapterLink>
  <ChapterLink href="05-worker">让 worker 自己核对进程号</ChapterLink>
  <ChapterLink href="06-reap">两个进程都退出了，咱们的 256 页呢？</ChapterLink>
</ChapterNav>

1. [同一个程序跑两回，进程表里记几份？](./01-process-table.md) 咱们在终端里同时启动两次 `sleep`，再动手给内核加一张进程表。
2. [按名字找程序，给第一个进程发 1 号](./02-spawn.md) 您用一份 `hello.elf` 装出两个进程，读读同一个栈地址里写了什么。
3. [调用 Yield，把处理器让给别人](./03-yield.md) 咱们把系统调用的返回值留给原来的进程。
4. [轮到谁了？换上它的寄存器和页表](./04-round-robin.md) 您用一个循环试试，只剩自己能运行的时候会怎么样。
5. [让 worker 自己核对进程号](./05-worker.md) 咱们从用户程序的汇编里找出 `Yield` 返回的地方。
6. [两个进程都退出了，咱们的 256 页呢？](./06-reap.md) 您把内核跑起来，再试试漏掉一次回收能不能查出来。

这回是内核自己启动了两个进程。要是咱们让一个程序启动另一个程序，还想知道对方最后返回了什么，就得在[下一站](../ch08-wait/index.md)给它留个地方存退出码了。
