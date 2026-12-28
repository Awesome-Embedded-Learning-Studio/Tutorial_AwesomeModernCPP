---
title: "第 2 站：管理物理内存"
description: "在第一站的内核里留出 256 页，用 C++23 写页池，检查借还和清零，再让 QEMU 里的内核自己报出空闲页数。"
chapter: 2
order: 0
sidebar_order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 2 站：管理物理内存

[第一站](../ch01-boot/index.md)快结束的时候，咱们在内核里打印了一行字，转头就把机器关了。这回笔者想在关机前借一页内存来放几个数。等笔者把页还了，您紧接着借走它，还能读到笔者写进去的数吗？

咱们给内核留出 1 MiB 的内存。要是咱们把每页定成 4096 字节，您算算能分出多少页？等咱们写好管理这些页的页池，您再到 QEMU 的串口上核对一下。内核检查过重新借到的页首，咱们就把页还了。您看第二行的空闲页数，内核用总页数减去页池记下的已借出页数就算出来了。

```text
reused frame: zeroed
free pages: 256
```

<ChapterNav variant="sub">
  <ChapterLink href="01-headers">RV64 内核里，哪些 C++ 头文件还能用？</ChapterLink>
  <ChapterLink href="02-page">占了 4096 字节，怎么还要写 alignas？</ChapterLink>
  <ChapterLink href="03-pool">写一个页池，take 拿一页，release 还一页</ChapterLink>
  <ChapterLink href="04-reuse">还回来的页，再借出去之前要清零</ChapterLink>
  <ChapterLink href="05-owner">给 unique_ptr 配一个还页的删除器</ChapterLink>
  <ChapterLink href="06-host-tests">页还了还去读，能不能把那一行找出来？</ChapterLink>
  <ChapterLink href="07-boot-pages">让内核自己报数，free pages: 256</ChapterLink>
</ChapterNav>

## 从哪儿接着写

请您用[第一站第五篇关机时的工程](../ch01-boot/05-shutdown.md)接着做，手写的代码仍在 `~/cppos-lab/mine`。咱们在第六篇单独做的清零实验就留在原处。要是您只取过第一站的参考代码，请跟着[头文件实验](./01-headers.md)把后面的工程也取回来。您手里有完整仓库的话就不用再下载了。

笔者把[第二站的参考工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cppos/ch02-frames)放在 `code/volumn_codes/vol8-labs/cppos/ch02-frames`。咱们在 `~/cppos-lab/lab` 里写独立的小程序。到了[第六篇，咱们要在 Linux 上试试还了页再去读会怎么样](./06-host-tests.md)。这时候咱们才在手写工程里新建 `build-02`，请您别沿用第一站的 `build`。

## 顺着借一页内存的过程往下做

1. [RV64 内核里，哪些 C++ 头文件还能用？](./01-headers.md) 咱们用同一个 Clang 编两次数组，看看为什么换个目标就找不到头文件了。
2. [占了 4096 字节，怎么还要写 alignas？](./02-page.md) 请您量一量相邻两页的起始地址。
3. [写一个页池，take 拿一页，release 还一页](./03-pool.md)。咱们把同一页连还两次，看看页数会不会算错。
4. [还回来的页，再借出去之前要清零](./04-reuse.md)。笔者往里面写满 99，等您再借出来数一遍。
5. [给 unique_ptr 配一个还页的删除器](./05-owner.md)。咱们用一对花括号试试页什么时候还回去。
6. [页还了还去读，能不能把那一行找出来？](./06-host-tests.md) 您在 Linux 上就能试，不用每回都启动 QEMU。
7. [让内核自己报数，free pages: 256](./07-boot-pages.md)。咱们从符号表里找出页池，再去看清零的指令。

第二站起的工程会向裸机 GCC 要头文件的位置，装法见[头文件那一篇](./01-headers.md)。

等空闲页数回到了 256，[下一站咱们拿这些页来建页表](../ch03-sv39/index.md)。
