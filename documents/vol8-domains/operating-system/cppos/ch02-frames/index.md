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

## 从哪儿接着写

请您用[第一站第八篇关机时的工程](../ch01-boot/08-shutdown.md)接着做，手写的代码仍在 `~/cppos-lab/mine`。咱们在第九篇单独做的清零实验就留在原处。要是您只取过第一站的参考代码，请跟着[头文件实验](./01-headers.md)把后面的工程也取回来。您手里有完整仓库的话就不用再下载了。

笔者把[第二站的参考工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cppos/ch02-frames)放在 `code/volumn_codes/vol8-labs/cppos/ch02-frames`。咱们在 `~/cppos-lab/lab` 里写独立的小程序。到了[第六篇，咱们要在 Linux 上试试还了页再去读会怎么样](./06-host-tests.md)。这时候咱们才在手写工程里新建 `build-02`，请您别沿用第一站的 `build`。

## 顺着借一页内存的过程往下做

1. [RV64 内核里，哪些 C++ 头文件还能用？](./01-headers.md) 咱们用同一个 Clang 编两次数组，看看为什么换个目标就找不到头文件了。
2. [占了 4096 字节，怎么还要写 alignas？](./02-page.md) 请您量一量相邻两页的起始地址。
3. [写一个页池，take 拿一页，release 还一页](./03-pool.md)。咱们把同一页连还两次，看看页数会不会算错。
4. [还回来的页，再借出去之前要清零](./04-reuse.md)。笔者往里面写满 99，等您再借出来数一遍。
5. [给 unique_ptr 配一个还页的删除器](./05-owner.md)。咱们用一对花括号试试页什么时候还回去。
6. [页还了还去读，能不能把那一行找出来？](./06-host-tests.md) 您在 Linux 上就能试，不用每回都启动 QEMU。
7. [让内核自己报数，free pages: 256](./07-boot-pages.md)。咱们从符号表里找出页池，再去看清零的指令。

## 笔者用的工具版本

咱们接着用 C++23 写代码。笔者在 Arch Linux（WSL2）里采集了编译和运行记录。给 RV64 编译的部分，笔者用的是 Clang 和 LLD 23.1.7，搭配 GCC 16.2.0 的裸机版 libstdc++ 头文件。咱们在 Linux 本地跑测试时用本地的 C++ 标准库。

笔者用 CMake 4.5.2 和 Ninja 1.13.2 构建内核，启动内核用的是 QEMU 11.2.0 和 OpenSBI 1.8.1。您要是在 Ubuntu 24.04 里跟着写，咱们就沿用[第一站装好的 LLVM 20](../ch01-boot/01-first-boot.md)。换了终端以后请您记得重新执行 `export PATH="/usr/lib/llvm-20/bin:$PATH"`。

笔者用[第一站提到的 Ubuntu 软件包](../ch01-boot/index.md)重跑测试时，给 Linux 测试选了 Ubuntu 的 GCC 13 头文件。笔者给 RV64 编译时仍用 GCC 16.2.0 的裸机头文件。要是您把 Clang 从 20.1.2 换回 18.1.3，到了第三站就可能在 `std::span` 里遇到[笔者编译时看到的报错](./01-headers.md)。

等空闲页数回到了 256，[下一站咱们拿这些页来建页表](../ch03-sv39/index.md)。
