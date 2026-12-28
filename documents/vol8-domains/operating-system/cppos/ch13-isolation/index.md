---
title: "第 13 站：一个程序出错，其他程序怎么办？"
description: "在 QEMU 里的 cppos 检查进程隔离，让普通用户进程遇到页故障时退出，给等着它的 Shell 送回结果，再从内外两层 Shell 退出。"
chapter: 13
order: 0
sidebar_order: 13
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 13 站：一个程序出错，其他程序怎么办？

咱们在[第十二站写好了 Shell](../ch12-shell/index.md)，一条命令运行完了，您就可以接着敲下一条。还记得 Shell 在哪儿等着这个程序返回吗？要是程序跑到 `Main` 的半道上，读了一个它根本没资格读的地址，咱们还能从 `Wait` 里等到结果吗？

```text
cppos> fault
fault: pid 3 cause 13 address 0
exit 141
cppos> hello
hello from user
```

这是[项目导读](../index.md)里请您试的 `fault` 和 `hello`。笔者从[第四篇的串口记录](./04-status.md)里摘了这几行，省去了中间两回带参数的 `fault`。在第十二站的工程里，咱们还没加这个自测程序。笔者头一回把它加进来的时候，模拟器连下一句 `hello` 都没等到就关了机。咱们还得改一改内核处理出错进程的那几行代码。

<ChapterNav variant="sub">
  <ChapterLink href="01-private-pages">同一个全局变量，两个进程各自读到了什么？</ChapterLink>
  <ChapterLink href="02-fault">让 fault 读一回空地址，再试试内核和代码页</ChapterLink>
  <ChapterLink href="03-report">究竟是谁访问了哪个地址？让内核把出错的缘由打出来</ChapterLink>
  <ChapterLink href="04-status">让出错的进程退掉，Shell 收到的 141 是哪来的？</ChapterLink>
  <ChapterLink href="05-prompt">fault 退出以后，回来的是原来那个 Shell 吗？</ChapterLink>
  <ChapterLink href="06-check">让 check 连着创建子进程，再试一次刚好越界的读写</ChapterLink>
  <ChapterLink href="07-exit">同样敲 exit，怎么一回又有提示符，一回就关机了？</ChapterLink>
</ChapterNav>

## 从两个进程都能写的地址开始

请您回到 Linux。咱们接着改 `~/cppos-lab/mine` 里的代码，这回的构建目录叫 `build-13`。要是咱们[让同一个程序运行两遍](./01-private-pages.md)，两个进程都往同一个地址写了数，您猜后写的那个会不会把前一个写的数给改掉？等咱们[请 fault 试一下页表的权限](./02-fault.md)，您还会发现进程连自己的代码都改不了。

您看到内核报错关机以后，咱们就[把处理器留下的原因和地址打出来](./03-report.md)。等咱们[请内核结束出错的普通用户进程](./04-status.md)，Shell 就能拿到孩子的退出码了。不过您怎么知道回来的是原来的 Shell？咱们用 [ps 看看它的进程编号](./05-prompt.md)。

## 最后一次 exit 交给谁

咱们还要[用 check 试一下进程表和缓冲区的边界](./06-check.md)。笔者头一回让 `check` 一口气创建了五个孩子，等到[在 Shell 里面又启动了一个 Shell](./07-exit.md)，怎么就只能创建四个了？等咱们把里面和外面的 Shell 挨个退掉，再回头看看[项目导读里留给 hello 的问题](../index.md)。

您可以打开 `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch13-isolation/`，对照着改自己的工程。咱们沿用[第一站](../ch01-boot/index.md)的工具，裸机的 C++23 头文件也照旧。

您要是多敲了几条命令，进程编号就会跟笔者的不一样。所以每回要比较编号，咱们都从刚开机的第一个 `cppos>` 开始。
